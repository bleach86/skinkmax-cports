pkgname = "skinkmax-desktop"
pkgver = "0.1"
pkgrel = 0
# X.Org on the framebuffer (fbdev: Skink Max has no KMS driver, so
# Xorg.wrap runs the server as root for any user on the console), its
# libinput input, IceWM, a font and a terminal: without a font, IceWM's
# text is blank and every label costs it a failed font search
depends = [
    "fonts-dejavu",
    "icewm",
    "rxvt-unicode",
    "xauth",
    "xinit",
    "xserver-xorg-input-libinput",
    "xserver-xorg-minimal",
    "xserver-xorg-video-fbdev",
]
# Chimera's startx needs each user's own ~/.xinitrc; ours, the same but
# for a fallback to /etc/X11/xinit/xinitrc, takes xinit's place, so
# "startx" starts IceWM for every user as installed
replaces = ["xinit"]
replaces_priority = 100
pkgdesc = "Skink Max's desktop: X.Org on the framebuffer with IceWM"
# startx is Chimera's, as cports' templates, BSD-2-Clause
license = "BSD-2-Clause"
url = "https://github.com/bleach86/skinkmax-cports"
# /etc/X11/xinit/xinitrc, upstream xinit's place for the system's session,
# which an admin may change; startx not offered as cmd:startx, which xinit
# provides, and apk would take for a conflict; no tests
options = ["etcfiles", "!scancmd", "!check"]


def install(self):
    self.install_license(self.files_path / "COPYING")
    self.install_bin(self.files_path / "startx")
    self.install_file(self.files_path / "xinitrc", "etc/X11/xinit", mode=0o755)
