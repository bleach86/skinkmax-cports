pkgname = "skinkmax-desktop"
pkgver = "0.1"
pkgrel = 1
_extra = "e98a7c627694d7a3da1749162dae708676a41c6e"
_schemes = "0912f35cd40a15c623b8168166f338e8c18b0a8d"
hostmakedepends = ["imagemagick", "librsvg-progs"]
# X.Org on the framebuffer (fbdev: Skink Max has no KMS driver, so
# Xorg.wrap runs the server as root for any user on the console), its
# libinput input, IceWM, a font and a terminal: without a font, IceWM's
# text is blank and every label costs it a failed font search; Ace of
# Penguins' card games; the icon theme with the terminal's icon; xrdb for
# the X resources
depends = [
    "ace-of-penguins",
    "adwaita-icon-theme-legacy",
    "fonts-dejavu",
    "icewm",
    "rxvt-unicode",
    "xauth",
    "xinit",
    "xrdb",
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
# startx is Chimera's, as cports' templates, BSD-2-Clause; the IceWM theme
# is icewm-extra's Arc-Dark, GPL-3.0; the terminal's colours are
# iTerm2-Color-Schemes', MIT; the skink is jimmiet's lizard from
# Openclipart, in the public domain
license = "BSD-2-Clause AND GPL-3.0-only AND MIT"
url = "https://github.com/bleach86/skinkmax-cports"
source = [
    f"https://github.com/ice-wm/icewm-extra/archive/{_extra}.tar.gz",
    f"!https://raw.githubusercontent.com/mbadolato/iTerm2-Color-Schemes/{_schemes}/Xresources/Ayu>Ayu.txt",
    "!https://openclipart.org/download/178417>lizard.svg",
]
sha256 = [
    "630b8610afc55a210a6f4d6270231c0eb20355bd6873692d92f9b3ebf0f6c96c",
    "87a2dd9d683e1401fc91af3ecfe9a5df786e836c65fabcacb04453893abeb718",
    "a92f98f87f3e7bb6fbbe76e9f3b1787d0a02d1aa4695d9282631b873e548cfaa",
]
# /etc/X11/xinit/xinitrc, upstream xinit's place for the system's session,
# /etc/icewm/theme and /etc/X11/Xresources, which an admin may change;
# startx not offered as cmd:startx, which xinit provides, and apk would
# take for a conflict; no tests
options = ["etcfiles", "!scancmd", "!check"]

# Arc-Dark's colours to Ayu's dark ones, as Skink Max's documentation has
# them: its panel, text, accent, dim text, disabled text, border and page
_ayu = {
    "2f343f": "14191f",
    "d3dae3": "e6e1cf",
    "5294e2": "ffb454",
    "7c818c": "8a9199",
    "76797f": "5c6773",
    "404552": "2d3640",
    "2d3036": "0f1419",
}


def build(self):
    # the start button's skink, the taskbar's height, and the wallpaper:
    # the skink on the documentation's page colour, the screen's size
    self.do(
        "rsvg-convert",
        "-h",
        "22",
        "-o",
        "start.png",
        self.chroot_sources_path / "lizard.svg",
    )
    self.do(
        "rsvg-convert",
        "-w",
        "400",
        "-o",
        "skink.png",
        self.chroot_sources_path / "lizard.svg",
    )
    self.do(
        "magick",
        "-size",
        "640x480",
        "xc:#0f1419",
        "skink.png",
        "-gravity",
        "center",
        "-composite",
        "wallpaper.png",
    )


def install(self):
    self.install_license(self.files_path / "COPYING")
    self.install_license("LICENSE.md", name="COPYING.theme")
    self.install_bin(self.files_path / "startx")
    self.install_file(self.files_path / "xinitrc", "etc/X11/xinit", mode=0o755)

    # the theme: Arc-Dark in Ayu's colours, with the skink for the start
    # button in place of its IceWM logos, DejaVu for its Verdana, and the
    # wallpaper
    theme = "usr/share/icewm/themes/SkinkMax"
    self.install_files("Arc-Dark", "usr/share/icewm/themes", name="SkinkMax")
    tdir = self.destdir / theme
    for f in ["screenshot.png", "taskbar/icewm.xpm", "taskbar/linux.xpm"]:
        self.uninstall(f"{theme}/{f}")
    for f in [*tdir.rglob("*.xpm"), tdir / "default.theme"]:
        s = f.read_text()
        for arc, ayu in _ayu.items():
            s = s.replace("#" + arc, "#" + ayu)
            s = s.replace("#" + arc.upper(), "#" + ayu)
        if f.name == "default.theme":
            s = s.replace('ThemeName="Arc-Dark"', 'ThemeName="Skink Max"')
            s = s.replace(
                'ThemeDescription="Arc-Dark theme for IceWM"',
                'ThemeDescription="Arc-Dark in Ayu\'s dark colours"',
            )
            s = s.replace('"rgb:4b/46/f6"', "#3a2a12")
            s = s.replace(
                'TitleFontNameXft="verdana:size=10:bold"',
                'TitleFontNameXft="DejaVu Sans:size=10:bold"',
            )
            s += (
                "DesktopBackgroundCenter=1\n"
                'DesktopBackgroundColor="#0f1419"\n'
                'DesktopBackgroundImage="wallpaper.png"\n'
            )
        f.write_text(s)
    self.install_file("start.png", f"{theme}/taskbar")
    self.install_file("wallpaper.png", theme)
    self.install_file(self.files_path / "theme", "etc/icewm")

    # X resources: Ayu's colours for the terminal, from the scheme's
    # Xresources, made the terminal's alone, after ours
    ayu = (self.sources_path / "Ayu.txt").read_text()
    ayu = ayu.replace("\n*.", "\nURxvt.")
    xres = self.destdir / "etc/X11/Xresources"
    self.install_file(self.files_path / "Xresources", "etc/X11")
    xres.write_text(xres.read_text() + ayu)
    self.install_file(
        self.files_path / "20skinkmax-xresources",
        "etc/X11/Xsession.d",
        mode=0o755,
    )
