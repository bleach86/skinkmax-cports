pkgname = "skinkmax-config"
pkgver = "1"
pkgrel = 3
# what it runs: dialog for the menus, tput, console-setup's setupcon and
# kbd's keymaps, shadow's useradd, usermod and passwd, dinitctl for SSH,
# util-linux's sfdisk, resizepart and hwclock, e2fsprogs' resize2fs (the
# resize2fs_once service), tzdb's zones, xinput for the mouse's settings on
# the running desktop
depends = [
    "console-setup",
    "dialog",
    "dinit",
    "e2fsprogs",
    "kbd",
    "ncurses",
    "openssh",
    "shadow",
    "tzdb",
    "util-linux",
    "util-linux-fdisk",
    "xinput",
]
pkgdesc = "Setup tool for Skink Max, raspi-config fitted to it"
license = "MIT"
url = "https://github.com/RPi-Distro/raspi-config"
# The service's targets are dinit-chimera's, on every system; cross builds
# can't install it in the sysroot (it pulls in the userland) to check them
skip_dependencies = ["usr/lib/dinit.d/*"]


def install(self):
    self.install_bin(self.files_path / "skinkmax-config")
    self.install_file(
        self.files_path / "resize2fs_once.sh",
        "usr/lib/skinkmax-config",
        mode=0o755,
        name="resize2fs_once",
    )
    self.install_service(self.files_path / "resize2fs_once", enable=True)
    # the first boot's setup, which does nothing without card/mkroot.sh's
    # /etc/skinkmax-first-boot
    self.install_service(self.files_path / "skinkmax-first-boot", enable=True)
    # raspi-config's, from the same commit as the script
    self.install_license(self.files_path / "LICENSE")
