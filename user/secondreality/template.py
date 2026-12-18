pkgname = "secondreality"
pkgver = "0_git20261117"
pkgrel = 5
_commit = "4079ed0b07bdbc8728b01f29b1e36f21ca3e3e0c"
archs = ["riscv64"]
build_style = "makefile"
make_build_args = ["-f", "skinkmax/Makefile"]
hostmakedepends = ["imagemagick"]
makedepends = ["libgus-devel", "libskinkmax-devel", "linux-headers"]
pkgdesc = "Future Crew's Second Reality (Second Reality++), on Skink Max"
license = "Unlicense AND GPL-2.0-or-later"
url = "https://github.com/XorJS/SecondRealityPlusPlus"
source = f"{url}/archive/{_commit}.tar.gz"
sha256 = "92ed36537c2c71165df6e6b8603f0dcaf0c0bc5f9c33a51e81ae390d7ebe4516"
# The Skink Max layer (files/skinkmax/, on libskinkmax) in place of SDL 3
# and OpenGL: the parts' 8-bit VGA frames copied to the framebuffer's
# 8-bit indexed mode with the palette in hardware, in VGA's 400-line frame
# at 70 Hz as the demo was made for (320x200, 320x400, 640x350), and the
# music played by the GUS (/dev/gus, through libgus), st3play's channels
# on its voices, or mixed by st3play to ALSA at 48 kHz without one; the
# console, its keyboard and ALSA libskinkmax's (GPL-2.0-or-later), the
# rest public domain, as the port is
# -fsigned-char: DOS-era code, written for x86's signed char; VISU's
# lsget() sign-extends the 3D scenes' moves through (char), which RISC-V's
# unsigned char turns into huge ones, so U2A's ships and U2E's city never
# come into view
tool_flags = {
    "CFLAGS": ["-O3", "-fsigned-char"],
    "CXXFLAGS": ["-O3", "-fsigned-char"],
}
# As duke3d and rott: DOS-era code, never written to avoid signed
# overflow, which the int hardening turns into a trap
hardening = ["!int"]
# no tests
options = ["!check"]


def post_extract(self):
    self.cp(self.files_path / "skinkmax", "skinkmax", recursive=True)


def install(self):
    self.install_bin("build-skinkmax/secondreality")
    self.install_file(
        self.files_path / "secondreality.desktop", "usr/share/applications"
    )
    # Its only icon past the Windows build's 32x32 face is the iOS app's,
    # 1024x1024, a size the hicolor theme doesn't have
    self.do(
        "magick",
        "iOS/Assets.xcassets/AppIcon.appiconset/AppIcon.png",
        "-resize",
        "256x256",
        "secondreality.png",
    )
    self.install_file(
        "secondreality.png", "usr/share/icons/hicolor/256x256/apps"
    )
    self.install_license("LICENSE.md")
