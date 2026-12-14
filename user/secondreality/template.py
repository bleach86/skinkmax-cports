pkgname = "secondreality"
pkgver = "0_git20261117"
pkgrel = 2
_commit = "4079ed0b07bdbc8728b01f29b1e36f21ca3e3e0c"
archs = ["riscv64"]
build_style = "makefile"
make_build_args = ["-f", "skinkmax/Makefile"]
makedepends = ["alsa-lib-devel"]
pkgdesc = "Future Crew's Second Reality (Second Reality++), on Skink Max"
license = "Unlicense AND GPL-2.0-or-later"
url = "https://github.com/XorJS/SecondRealityPlusPlus"
source = f"{url}/archive/{_commit}.tar.gz"
sha256 = "92ed36537c2c71165df6e6b8603f0dcaf0c0bc5f9c33a51e81ae390d7ebe4516"
# The Skink Max layer (patches/01-skinkmax.patch) in place of SDL 3 and
# OpenGL: the parts' 8-bit VGA frames copied to the framebuffer's 8-bit
# indexed mode with the palette in hardware, in VGA's 400-line frame at
# 70 Hz as the demo was made for (320x200, 320x400, 640x350), and the
# music played by the GUS (/dev/gus), st3play's channels on its voices, or
# mixed by st3play to ALSA at 48 kHz without one; the console and its
# keyboard are Cave Story's layer's code (GPL-2.0-or-later), the rest
# public domain, as the port is
# -fsigned-char: DOS-era code, written for x86's signed char; VISU's
# lsget() sign-extends the 3D scenes' moves through (char), which
# RISC-V's unsigned char turns into huge ones, so U2A's ships and U2E's
# city never come into view
tool_flags = {
    "CFLAGS": ["-O3", "-fsigned-char"],
    "CXXFLAGS": ["-O3", "-fsigned-char"],
}
# As duke3d and rott: DOS-era code, never written to avoid signed
# overflow, which the int hardening turns into a trap
hardening = ["!int"]
# no tests
options = ["!check"]


def install(self):
    self.install_bin("build-skinkmax/secondreality")
    self.install_license("LICENSE.md")
