"""A General MIDI SoundFont as GUS patches: soundfont-to-gus.py FONT OUT

A SoundFont's instrument is recordings in layers, each with its own filter
and envelopes, where a GUS patch is one recording a key, played as it is.
So each instrument is recorded as FluidSynth plays it, all its layers and
filters in the recording, at a few of the keys the font's own recordings
are of, and that made a patch: its fall taken out and given to the GF1's
envelope, a loop found in what's left, and the treble that the GF1's
interpolation takes away put back beforehand. Drums are played once.

OUT gets the patches, M<program>.pat and D<kit><key>.pat, and a TiMidity
config of them, OUT's own name with .cfg: bank 0, and a drumset for each of
the font's drum kits. A drum that sounds the same in two kits is there once.

Copyright (C) 2026 Skink Max

This program is free software; you can redistribute it and/or modify it
under the terms of the GNU General Public License as published by the Free
Software Foundation; either version 2 of the License, or (at your option)
any later version.
"""

import ctypes
import os
import struct
import sys
from itertools import pairwise
from multiprocessing import get_context
from pathlib import Path

import numpy as np

# FluidSynth's rate, and the velocity the recordings are of
FLUID_RATE = 44100
FLUID_WARN = 2
VELOCITY = 100
# Its gain, and the patches' own, with room for the standard kit's loudest
# drums. A note's loudness goes as its velocity squared, and a patch is a
# full one's
FLUID_GAIN = 0.5
GAIN = (127 / VELOCITY) ** 2 * 0.545 / (FLUID_GAIN * 2**0.5)

# The keys a recording is for: those next to each other are joined up to so
# many, and one for more than so many is made at several of them
JOINED_KEYS = 7
WIDEST = 16
# How long a held note goes before it loops, and the shortest loop
LOOPED_SECONDS = 0.7
SHORTEST_LOOP = 0.4
# How near its loudest a note is at its peak, in dB: past that it wavers
NEAR_PEAK = 1.5
# How far its treble is over the hiss for a recording to be 8-bit, in dB
OVER_HISS = 2
# How long a note is held to be recorded
HOLD = 5

# The drums' keys
DRUM_KEYS = range(27, 88)
DRUM_CHANNEL = 9

# The patches' samples: their modes, and the envelope's levels, 255 to 0
# over 96 dB, with 28 voices playing
BITS_16 = 0x01
LOOPING = 0x04
SUSTAIN = 0x20
ENVELOPE = 0x40
LEVELS_PER_DB = 255 / 96
ENVELOPE_VOICES = 28
MIDDLE = 7


def db(power):
    return 10 * np.log10(power)


class FluidSynth:
    def __init__(self, font):
        self.lib = lib = ctypes.CDLL("libfluidsynth.so.3")
        pointer = ctypes.c_void_p
        lib.new_fluid_settings.restype = pointer
        lib.new_fluid_synth.restype = pointer
        lib.fluid_settings_setnum.argtypes = [
            pointer,
            ctypes.c_char_p,
            ctypes.c_double,
        ]
        lib.fluid_synth_get_sfont.restype = pointer
        # No word of a synth having no instruments, as it hasn't at first
        lib.fluid_set_log_function(FLUID_WARN, None, None)
        self.settings = settings = pointer(lib.new_fluid_settings())
        lib.fluid_settings_setnum(settings, b"synth.gain", FLUID_GAIN)
        lib.fluid_settings_setnum(settings, b"synth.sample-rate", FLUID_RATE)
        for name in (
            b"synth.reverb.active",
            b"synth.chorus.active",
            b"synth.lock-memory",
        ):
            lib.fluid_settings_setint(settings, ctypes.c_char_p(name), 0)
        synth = pointer(lib.new_fluid_synth(settings))
        name = ctypes.c_char_p(os.fsencode(font))
        if lib.fluid_synth_sfload(synth, name, 1) < 0:
            sys.exit(f"{font}: FluidSynth can't read it")
        self.font = pointer(lib.fluid_synth_get_sfont(synth, 0))
        lib.fluid_synth_remove_sfont(synth, self.font)
        lib.delete_fluid_synth(synth)

    def write(self, frames):
        out = np.zeros(frames * 2, np.float32)
        at = out.ctypes.data_as(ctypes.c_void_p)
        self.lib.fluid_synth_write_float(self.synth, frames, at, 0, 2, at, 1, 2)
        return out.reshape(-1, 2).astype(float)

    def note(self, channel, program, key, hold, tail):
        """A note held for hold seconds, and tail more, in stereo. In a synth
        of its own: one that has played others starts a note a little
        differently"""
        lib = self.lib
        self.synth = synth = ctypes.c_void_p(lib.new_fluid_synth(self.settings))
        lib.fluid_synth_add_sfont(synth, self.font)
        lib.fluid_synth_program_change(synth, channel, program)
        # Volume and expression full, the pan in the middle
        for control, value in ((7, 127), (11, 127), (10, 64)):
            lib.fluid_synth_cc(synth, channel, control, value)
        lib.fluid_synth_noteon(synth, channel, key, VELOCITY)
        held = self.write(int(hold * FLUID_RATE))
        lib.fluid_synth_noteoff(synth, channel, key)
        rest = self.write(int(tail * FLUID_RATE))
        lib.fluid_synth_remove_sfont(synth, self.font)
        lib.delete_fluid_synth(synth)
        return np.concatenate([held, rest])


class SoundFont:
    """What a SoundFont says of its presets"""

    def __init__(self, path):
        data = Path(path).read_bytes()
        # The preset data's chunks
        self.chunks = {}
        at = data.index(b"pdta", data.rindex(b"LIST", 0, data.rindex(b"phdr")))
        at += 4
        while at + 8 <= len(data):
            name, size = struct.unpack_from("<4sI", data, at)
            if name[:1] not in b"pis":
                break
            self.chunks[name.decode()] = data[at + 8 : at + 8 + size]
            at += 8 + size
        # Each preset's name, program, bank and first zone
        headers = self.chunks["phdr"]
        self.presets = [
            struct.unpack_from("<20sHHH", headers, i)
            for i in range(0, len(headers), 38)
        ]

    def drum_kits(self):
        return {p: n for n, p, bank, _ in self.presets[:-1] if bank == 128}

    def generators(self, level, zone):
        bags, gens = self.chunks[level + "bag"], self.chunks[level + "gen"]
        first = struct.unpack_from("<H", bags, zone * 4)[0]
        last = struct.unpack_from("<H", bags, zone * 4 + 4)[0]
        return dict(
            struct.unpack_from("<HH", gens, i * 4) for i in range(first, last)
        )

    def zones(self, program):
        """The keys each of a preset's recordings is for: the first, the
        last, and the one it's of"""

        def limits(gens, which):
            value = gens.get(which, 127 << 8)
            return value & 255, value >> 8

        def in_reach(gens):
            low, high = limits(gens, 44)
            return low <= VELOCITY <= high

        order = [p[1:3] for p in self.presets[:-1]].index((program, 0))
        out = []
        for z in range(self.presets[order][3], self.presets[order + 1][3]):
            preset = self.generators("p", z)
            if 41 not in preset or not in_reach(preset):
                continue
            at = preset[41] * 22 + 20
            inst = self.chunks["inst"]
            first = struct.unpack_from("<H", inst, at)[0]
            last = struct.unpack_from("<H", inst, at + 22)[0]
            whole = {}
            for y in range(first, last):
                gens = self.generators("i", y)
                if 53 not in gens:
                    if y == first:
                        whole = gens
                    continue
                gens = {**whole, **gens}
                if not in_reach(gens):
                    continue
                low = max(limits(preset, 43)[0], limits(gens, 43)[0])
                high = min(limits(preset, 43)[1], limits(gens, 43)[1])
                root = gens.get(58, 65535)
                if root > 127:
                    root = self.chunks["shdr"][gens[53] * 46 + 40]
                # Its coarse tuning, signed
                tuning = gens.get(51, 0) + preset.get(51, 0)
                if tuning > 32767:
                    tuning -= 65536
                if low <= high:
                    out.append((low, high, root - tuning))
        return out

    def split(self, program):
        """The keys of each recording to make: the first, the last, and the
        one to record, one the font has a recording of where it can be"""
        zones = self.zones(program)
        cuts = sorted({z[0] for z in zones} | {z[1] + 1 for z in zones})
        out = []
        for low, end in pairwise(cuts):
            roots = [r for a, b, r in zones if a <= low and b >= end - 1]
            if roots:
                near = min(roots, key=lambda r: abs(r - (low + end) / 2))
                out.append([low, end - 1, near])

        def width(i):
            return out[i + 1][1] - out[i][0]

        while len(out) > 1:
            i = min(range(len(out) - 1), key=width)
            if width(i) >= JOINED_KEYS:
                break
            a, b = out[i : i + 2]
            wider = a if a[1] - a[0] >= b[1] - b[0] else b
            out[i : i + 2] = [[a[0], b[1], wider[2]]]
        for part in out:
            part[2] = int(np.clip(part[2], part[0], part[1]))
        out[0][0] = 0
        out[-1][1] = 127
        parts = []
        for low, high, root in out:
            # Of those that are played, near enough
            a, b = max(low, 24), min(high, 108)
            count = max(1, -(-(b - a + 1) // WIDEST))
            if count == 1:
                parts.append([low, high, root])
                continue
            edges = [a + (b - a + 1) * i // count for i in range(count + 1)]
            edges[0], edges[-1] = low, high + 1
            for i, (first, end) in enumerate(pairwise(edges)):
                if first <= root < end:
                    at = root
                else:
                    at = (max(first, a) + min(end - 1, b)) // 2
                parts.append([first, end - 1, at])
        return parts


#
# The recordings
#


def bands(x, rate):
    """The power in each part of the spectrum"""
    power = np.abs(np.fft.rfft(x)) ** 2
    f = np.fft.rfftfreq(len(x), 1 / rate)
    edges = (60, 250, 800, 2500, 5500, 9500)
    return (
        np.array([power[(f >= a) & (f < b)].sum() for a, b in pairwise(edges)])
        + 1e-9
    )


def to_mono(x):
    """Both sides together, or the louder of them, as loud as the two, where
    they'd cancel"""
    both = x.sum(1)
    left, right = x[:, 0], x[:, 1]
    worst = 0
    for part in (slice(0, int(0.15 * FLUID_RATE)), slice(0, len(x))):
        apart = bands(left[part], FLUID_RATE) + bands(right[part], FLUID_RATE)
        together = bands(both[part], FLUID_RATE) / 2
        heard = apart > apart.max() * 1e-4
        worst = min(worst, db(together / apart)[heard].min())
    if worst > -3:
        return both * GAIN
    left_power, right_power = (left**2).sum(), (right**2).sum()
    louder = left if left_power >= right_power else right
    total = 2 * (left_power + right_power)
    return louder * np.sqrt(total / (louder**2).sum()) * GAIN


def rate_for(x):
    """The lowest rate that has a recording's treble"""
    power = np.abs(np.fft.rfft(x)) ** 2
    f = np.fft.rfftfreq(len(x), 1 / FLUID_RATE)
    total = power.sum()

    def above(hz):
        return db(power[f > hz].sum() / total + 1e-12)

    if above(4800) < -60 or above(2700) < -42:
        return 11025
    return 22050 if above(9800) < -42 else 32000


def resample(x, rate):
    # Nothing left above what the rate has
    n = np.arange(-64, 65)
    cut = 2 * min(12500, rate * 0.45) / FLUID_RATE
    x = np.convolve(x, np.sinc(n * cut) * cut * np.blackman(129), "same")
    at = np.arange(int(len(x) * rate / FLUID_RATE)) * FLUID_RATE / rate
    whole = at.astype(int)
    taps = np.arange(-12, 13)
    off = (at - whole)[:, None] - taps
    window = np.cos(np.clip(off / 13, -1, 1) * np.pi / 2) ** 2
    near = np.pad(x, (12, 14))[whole[:, None] + 12 + taps]
    return (near * (np.sinc(off) * window)).sum(1)


def lift_treble(x, rate):
    """What the GF1's linear interpolation takes away, put back"""
    size = len(x) + 512
    f = np.fft.rfftfreq(size, 1 / rate)
    lift = np.maximum(np.sinc(f / rate) ** 2, 0.4)
    return np.fft.irfft(np.fft.rfft(x, size) / lift, size)[: len(x)]


def record(x, rate):
    return lift_treble(resample(x, rate), rate)


def loudness(x, seconds, rate):
    """In dB, each so many seconds"""
    size = int(seconds * rate)
    count = len(x) // size
    parts = x[: count * size].reshape(count, size)
    return db((parts**2).mean(1) + 1e-12)


def over_hiss(x, rate):
    """How far its quietest treble is over an 8-bit recording's hiss, dB"""
    power = bands(x, rate)[3:] * 2 / len(x) ** 2
    hiss = 1 / 127**2 / 6 * np.array([3000, 4000]) / (rate / 2)
    return db(power / hiss).min()


def likest(x, first, last, shortest, longest, rate, step):
    """The loop within first to last whose start is likest its end: how
    like, from 1 down, the start and the end"""
    window = int(0.05 * rate)
    size = 1 << int(np.ceil(np.log2(len(x[:last]) + window)))
    spectrum = np.fft.rfft(x[:last], size)
    energy = np.concatenate([[0], np.cumsum(x[:last] ** 2)])
    best = (-9, first + window, last)
    for end in range(last, first + int(shortest * rate), -step):
        start = max(first, end - int(longest * rate), window)
        stop = end - int(shortest * rate)
        if stop - start < 10:
            continue
        tail = x[end - window : end]
        match = np.fft.irfft(spectrum * np.conj(np.fft.rfft(tail, size)), size)[
            start - window : stop - window
        ]
        there = energy[start:stop] - energy[start - window : stop - window]
        match = match / np.sqrt(there * (tail**2).sum() + 1e-9)
        i = int(match.argmax())
        if match[i] > best[0] + 0.002:
            best = (match[i], start + i, end)
    return best


def find_loop(x, first, last, shortest, longest, rate):
    if rate < 30000:
        step = max(1, int(0.02 * rate))
        return likest(x, first, last, shortest, longest, rate, step)
    # At half the rate first, then to the sample
    half = np.convolve(x, [0.25, 0.5, 0.25], "same")[::2]
    step = max(1, int(0.02 * (rate / 2)))
    like, start, end = likest(
        half, first // 2, last // 2, shortest, longest, rate / 2, step
    )
    window = int(0.05 * rate)
    start, end = start * 2, end * 2
    tail = x[end - window : end]
    near = []
    for at in range(start - 4, start + 5):
        if at < window:
            continue
        part = x[at - window : at]
        power = (part**2).sum() * (tail**2).sum()
        near.append((np.dot(part, tail) / np.sqrt(power + 1e-9), at))
    like, start = max(near)
    return like, start, end


#
# The patches
#


# An envelope's rates, as the GF1's ramp has them, and the dB a second each is
RATE_BYTES = np.array([s | q << 6 for q in range(4) for s in range(1, 64)])
RATES = (
    (RATE_BYTES & 63)
    / 8.0 ** (RATE_BYTES >> 6)
    * (617400 / ENVELOPE_VOICES / 16)
    / LEVELS_PER_DB
)


def rate_byte(db_per_second):
    want = np.log(np.maximum(db_per_second, 1e-9))
    nearest = np.abs(np.log(RATES) - np.expand_dims(want, -1)).argmin(-1)
    return RATE_BYTES[nearest]


def true_rate(db_per_second):
    """The nearest the GF1 has"""
    want = np.log(np.maximum(db_per_second, 1e-9))
    nearest = np.abs(np.log(RATES) - np.expand_dims(want, -1)).argmin(-1)
    return RATES[nearest]


def level_byte(level, least=0):
    return int(np.clip(round(255 + level * LEVELS_PER_DB), least, 255))


def frequency(key):
    return round(440000 * 2 ** ((key - 69) / 12))


def sample(x, rate, keys, mode, envelope=None, pan=MIDDLE, loop=(0, 0)):
    low, high, root = keys
    x = np.clip(x, -1, 1)
    if mode & BITS_16:
        width = 2
        data = np.round(x * 32767).astype("<i2").tobytes()
    else:
        width = 1
        dither = np.random.default_rng(1).random(len(x)) - 0.5
        data = np.clip(np.round(x * 127 + dither), -128, 127)
        data = data.astype(np.int8).tobytes()
    bottom = top = 0
    if low:
        bottom = frequency(low)
        bottom -= (bottom - frequency(low - 1)) // 2
    top = frequency(high)
    top += (frequency(high + 1) - top) // 2 - 1
    rates, levels = envelope or ([0] * 6, [0] * 6)
    head = struct.pack(
        "<7sBiiiHiiihB6B6B6xBhH36x",
        b"",
        0,
        len(data),
        loop[0] * width,
        loop[1] * width,
        rate,
        bottom,
        top,
        frequency(root),
        0,
        pan,
        *rates,
        *levels,
        mode,
        60,
        1024,
    )
    return head + data


def patch(samples):
    data = b"".join(samples)
    return (
        struct.pack(
            "<12s10s60sBBBHHI36x",
            b"GF1PATCH110",
            b"ID#000002",
            b"",
            1,
            14,
            0,
            len(samples),
            127,
            len(data),
        )
        + struct.pack("<H16sIB40x", 0, b"", len(data), 1)
        + struct.pack("<BBIB40x", 0, 0, len(data), len(samples))
        + data
    )


def limit(x, rate):
    """No louder than full: turned down smoothly around where it would be"""
    reach = int(0.003 * rate)
    gain = 1 / np.maximum(np.abs(x), 1)
    if gain.min() == 1:
        return x
    window = 2 * reach + 1
    least = np.lib.stride_tricks.sliding_window_view(
        np.pad(gain, 2 * reach, constant_values=1), window
    ).min(1)
    smooth = np.hanning(window + 2)[1:-1]
    return x * np.convolve(least, smooth / smooth.sum(), "valid")


def played_once(x, rate, longest):
    """One that dies away by itself, to where it's gone, faded there"""
    level = loudness(x, 0.01, rate)
    gone = np.nonzero(level > level.max() - 40)[0][-1]
    size = min(int((gone + 2) * 0.01 * rate), int(longest * rate), len(x))
    x = x[:size].copy()
    fade = min(size // 4, int(0.25 * rate))
    x[-fade:] *= np.linspace(1, 0, fade) ** 2
    return x


def release_rate(level, held):
    """How fast a note let go falls, in dB a second, from its loudness each
    0.02 s after"""
    gone = np.nonzero(level < level[0] - 40)[0]
    if len(gone):
        return 40 / max(0.02, (gone[0] + 1) * 0.02)
    return max(8, level[0] - level[-1])


def envelopes(t, drops, knees, slows):
    """What each envelope takes off by each time, in dB: a drop by the knee,
    and a fall after it that goes on, or none at 0. A drop of nothing is over
    as it starts, and the fall with it, whatever its knee"""
    drops = np.round(drops * LEVELS_PER_DB) / LEVELS_PER_DB
    fast = true_rate(drops / knees)
    slow = np.where(slows > 0, true_rate(slows), 0)
    knee = (drops / fast)[..., None]
    return -np.minimum(t, knee) * fast[..., None] - (
        np.maximum(t - knee, 0) * slow[..., None]
    )


def fall_of(t, level, peaks, loop_end):
    """The envelope for a held note, from its loudness and its peaks in dB
    at each time: the drop, its knee, and the fall after. The recording has
    the note's own shape as far as the loop's end, whatever the envelope is,
    if there's room for what makes up for it; past that there's the
    envelope alone. So it's the one that plays the nearest to the note"""
    heard = level > level.max() - 35
    looped = (t > loop_end - 0.6) & (t < loop_end)
    before = t < loop_end

    def off(drops, knees, slows):
        fall = envelopes(t, drops, knees, slows)
        flat = level - fall
        middle = flat[..., looped].mean(-1, keepdims=True)
        # Too loud to be recorded, all of it is quieter
        over = (peaks - fall)[..., before].max(-1, keepdims=True)
        plays = np.where(before, level, middle + fall) - np.maximum(over, 0)
        error = ((plays - level)[..., heard] ** 2).mean(-1)
        # And the loop as level as can be
        return error + flat[..., looped].var(-1) / 2

    def best(drops, knees, slows):
        grid = np.meshgrid(drops, knees, slows, indexing="ij")
        grid = [g.ravel() for g in grid]
        i = off(*grid).argmin()
        return [g[i] for g in grid]

    drop, knee, slow = best(
        np.concatenate([[0], np.geomspace(0.5, 60, 20)]),
        np.geomspace(0.2, 4, 14),
        np.concatenate([[0], np.geomspace(1.01, 120, 20)]),
    )
    for spread in (1.25, 1.06):
        near = np.geomspace(1 / spread, spread, 7)
        drop, knee, slow = best(drop * near, knee * near, slow * near)
    return drop, knee, slow


def melodic(job):
    """One recording of an instrument: its sample, or None if it's silent"""
    program, keys = job
    root = keys[2]
    x = fluid.note(0, program, root, HOLD, 1.0)
    if abs(x).max() < 1e-4:
        return None
    x = to_mono(x)
    rate = rate_for(x[: int(1.5 * FLUID_RATE)])
    x = record(x, rate)
    held, let_go = x[: HOLD * rate], x[HOLD * rate :]
    level = loudness(held, 0.05, rate)
    if level.max() < -70:
        return None
    t = (np.arange(len(level)) + 0.5) * 0.05
    peak_at = t[(level >= level.max() - NEAR_PEAK).argmax()]
    after = loudness(let_go, 0.02, rate)
    release = release_rate(after, held)

    # The sound effects' programs, and the drums near them, are played
    # through where they can be
    dead = np.nonzero(level > level.max() - 42)[0][-1] * 0.05
    if dead < (2.6 if program >= 112 else 1.6):
        x = played_once(held, rate, 5.0)
        peak = abs(x).max()
        x = x / (peak * 1.02)
        mode = (
            SUSTAIN
            | ENVELOPE
            | (BITS_16 if over_hiss(x, rate) <= OVER_HISS else 0)
        )
        down = rate_byte(max(release if after[0] > -60 else 100, 20))
        start = level_byte(20 * np.log10(peak), 1)
        envelope = ([63] * 3 + [down] * 3, [start] * 3 + [0] * 3)
        return sample(x, rate, keys, mode, envelope)

    length = LOOPED_SECONDS
    if peak_at > 0.25:
        length = max(length, min(peak_at + 0.7, 2.0))
    if program >= 120:
        length = 2.4
    peak_at = min(peak_at, 2.0)
    size = int(0.05 * rate)
    peaks = np.abs(held[: len(level) * size]).reshape(-1, size).max(1)
    drop, knee, slow = fall_of(t, level, 20 * np.log10(peaks + 1e-9), length)
    n = np.arange(len(held)) / rate
    fall = envelopes(n, drop, knee, slow)
    flat = held * 10 ** (-fall / 20)

    first = int(max(0.12, min(peak_at, length - SHORTEST_LOOP - 0.2)) * rate)
    like, start, end = find_loop(
        flat,
        first,
        int(length * rate),
        SHORTEST_LOOP,
        1.8 if program >= 120 else 0.9,
        rate,
    )
    # Its end crossed over to what comes before its start: by power where
    # the two aren't alike
    cross = min(int(0.06 * rate), start - 1, (end - start) // 2)
    up = np.linspace(0, 1, cross)
    down = 1 - up
    if like < 0.7:
        up, down = np.sqrt(up), np.sqrt(down)
    x = flat[:end].copy()
    x[end - cross :] = (
        x[end - cross :] * down + flat[start - cross : start] * up
    )

    peak = abs(x).max()
    top = 20 * np.log10(peak)
    x /= peak * 1.02
    begin = level_byte(top, 1)
    middle = level_byte(top - drop)
    # One that goes on falling falls to nothing
    last = 0 if slow > 0 else middle
    rates = [
        63,
        rate_byte(drop / knee),
        rate_byte(slow),
        *[rate_byte(release)] * 3,
    ]
    mode = LOOPING | SUSTAIN | ENVELOPE
    mode |= BITS_16 if over_hiss(x, rate) <= OVER_HISS else 0
    envelope = (rates, [begin, middle, last, 0, 0, 0])
    return sample(x, rate, keys, mode, envelope, loop=(start, end))


def drum(job):
    """A kit's drum: what it sounds like, to tell two apart by, and its
    sample; or None if the kit has none"""
    kit, key = job
    x = fluid.note(DRUM_CHANNEL, kit, key, HOLD, 0)
    if abs(x).max() < 1e-4:
        return None
    left, right = np.sqrt((x**2).mean(0))
    pan = round(np.arctan2(right, left) / (np.pi / 2) * 15)
    pan = MIDDLE if pan in (7, 8) else int(np.clip(pan, 0, 15))
    x = to_mono(x)
    rate = max(22050, rate_for(x[:FLUID_RATE]))
    y = limit(played_once(record(x, rate), rate, 5), rate)
    quiet = abs(y).max() <= 0.3 or over_hiss(y, rate) <= OVER_HISS
    mode = BITS_16 if quiet else 0
    return x[::3].astype(np.float32), sample(
        y, rate, (0, 127, 60), mode, pan=pan
    )


def same_drum(a, b):
    a_power, b_power = np.dot(a, a), np.dot(b, b)
    like = np.dot(a, b) / np.sqrt(a_power * b_power + 1e-12)
    return like > 0.9 and abs(db(a_power / b_power)) < 1


def open_synth(path):
    global fluid
    fluid = FluidSynth(path)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__.splitlines()[0])
    path, out = sys.argv[1], Path(sys.argv[2])
    out.mkdir(parents=True, exist_ok=True)
    font = SoundFont(path)
    # The GS's kits, not a drum line's or an orchestra's own
    kits = sorted(
        k for k in font.drum_kits() if k <= 48 and (k % 8 == 0 or k == 25)
    )
    parts = [(p, keys) for p in range(128) for keys in font.split(p)]
    drums = [(kit, key) for kit in kits for key in DRUM_KEYS]
    jobs = len(os.sched_getaffinity(0))
    with get_context("spawn").Pool(jobs, open_synth, (path,)) as pool:
        recordings = pool.map(melodic, parts, chunksize=2)
        drum_recordings = pool.map(drum, drums, chunksize=4)

    config = ["bank 0"]
    for program in range(128):
        samples = [
            r for (p, _), r in zip(parts, recordings) if p == program and r
        ]
        if samples:
            name = f"M{program:03}"
            (out / f"{name}.pat").write_bytes(patch(samples))
            config.append(f"{program} {name}")
    kept = {}
    for kit in kits:
        config.append(f"drumset {kit}")
        for (of, key), made in zip(drums, drum_recordings):
            if of != kit or not made:
                continue
            sound, data = made
            name = None
            for other, other_sound in kept.get(key, []):
                if same_drum(sound, other_sound):
                    name = other
            if not name:
                name = f"D{kit:02}{key:03}"
                kept.setdefault(key, []).append((name, sound))
                (out / f"{name}.pat").write_bytes(patch([data]))
            config.append(f"{key} {name}")
    (out / f"{out.name}.cfg").write_text("\n".join(config) + "\n")


if __name__ == "__main__":
    main()
