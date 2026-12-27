pkgname = "base-skinkmax"
pkgver = "0.1"
pkgrel = 23
archs = ["riscv64"]
hostmakedepends = ["python-pillow"]
makedepends = ["linux-headers"]
depends = [
    # alsactl, which keeps the volumes over a restart (the alsa-state
    # service)
    "alsa-utils",
    # the time, from the network: the MiSTer's clock is only what it was
    # when the core was loaded, 1970 if the MiSTer had no time yet
    "chrony",
    "dhcpcd",
    "font-terminus-skinkmax",
    "linux-skinkmax",
    "opensbi-skinkmax",
    "ppp",
    # dhcpcd needs a resolvconf; any other makes /etc/resolv.conf a link at
    # each boot, over the name servers set there
    "resolvconf-none",
]
# Skink Max's name in base-files' os-release and login banner,
# dinit-chimera's sysctl files, openssh's ssh-keygen service, shadow's
# useradd defaults, console-setup's settings and dhcpcd's (below);
# versioned, so subpackages follow (base-skinkmax-dinit replaces
# openssh-dinit)
replaces = [
    "base-files>=0",
    "console-setup>=0",
    "dhcpcd>=0",
    "dinit-chimera>=0",
    "openssh>=0",
    "shadow>=0",
]
replaces_priority = 100
# OpenSBI or the picture changing makes SKINKMAX.BIN again
triggers = ["/usr/lib/opensbi/skinkmax", "/usr/lib/skinkmax"]
pkgdesc = "Chimera base package for Skink Max"
# pppfresh, bootlog and watchdog are ours; the boot picture is public domain
license = "GPL-2.0-only"
url = "https://github.com/bleach86/skinkmax-cports"
# dhcpcd's own service, enabled
broken_symlinks = ["usr/lib/dinit.d/boot.d/dhcpcd"]
# The services' targets are dinit-chimera's, on every system; cross builds
# can't install it in the sysroot (it pulls in the userland) to check them
skip_dependencies = ["usr/lib/dinit.d/*"]
# Our ssh-keygen service replaces openssh's, so it mustn't provide
# svc:ssh-keygen too: two providers of it conflict, and apk would leave
# base-skinkmax-dinit (an install-if) out
skip_providers = ["usr/lib/dinit.d/ssh-keygen"]
# pppd reads its peers only from /etc/ppp/peers, useradd its defaults
# only from /etc/default/useradd, setupcon its font only from
# /etc/default/console-setup, dhcpcd its settings only from /etc/dhcpcd.conf
options = ["etcfiles"]


def build(self):
    from cbuild.util import compiler

    for f in [
        "pppfresh.c",
        "bootlog.c",
        "watchdog.c",
        "mkpic.py",
        "art/lizard.png",
    ]:
        self.cp(self.files_path / f, ".")

    cc = compiler.C(self)
    cc.invoke(["pppfresh.c"], "pppfresh", flags=["-Wall", "-Wextra"])
    cc.invoke(["bootlog.c"], "bootlog", flags=["-Wall"])
    cc.invoke(["watchdog.c"], "watchdog", flags=["-Wall", "-Wextra"])

    # The boot loader's picture: jimmiet's "lizard" (openclipart.org/
    # detail/178417, public domain), files/art/lizard.svg, as Inkscape
    # draws it 400 pixels wide (files/art/lizard.png):
    #   inkscape --export-type=png --export-area-drawing --export-width=400 \
    #     --export-filename=lizard.png lizard.svg
    self.do(
        "python3",
        "mkpic.py",
        "lizard.png",
        "SKINKMAX.PIC",
    )


def install(self):
    # the boot file, made by the kernel hook
    self.install_file(
        self.files_path / "99-skinkmax-kernel.sh",
        "usr/lib/kernel.d",
        mode=0o755,
    )
    self.install_file("SKINKMAX.PIC", "usr/lib/skinkmax")

    # devices and defaults
    self.install_file(
        self.files_path / "71-skinkmax.rules", "usr/lib/udev/rules.d"
    )
    self.install_file(self.files_path / "hwclock", "usr/share/skinkmax")
    self.install_file(self.files_path / "resolv.conf", "usr/share/skinkmax")
    self.install_tmpfiles(self.files_path / "skinkmax.conf", name="skinkmax")
    # dinit-chimera's sysctl files in its place, but for the keys of what
    # the kernel doesn't have (perf events, kexec, BPF), made optional:
    # /etc/sysctl.d stays the admin's
    for f in ["10-chimera.conf", "10-chimera-user.conf", "20-bpf.conf"]:
        self.install_file(self.files_path / "sysctl" / f, "usr/lib/sysctl.d")

    # bash: the prompt, history and ls colours for every account, and
    # the shell new accounts get
    self.install_file(
        self.files_path / "bash/skinkmax.sh", "usr/share/bash/bashrc.d"
    )
    self.install_file(self.files_path / "default/useradd", "etc/default")
    # the console's font, which setupcon loads at boot
    self.install_file(self.files_path / "default/console-setup", "etc/default")

    # the network: the MiSTer's Ethernet port, where there's one
    self.install_file(self.files_path / "dhcpcd.conf", "etc")
    self.install_dir("usr/lib/dinit.d/boot.d")
    self.install_link("usr/lib/dinit.d/boot.d/dhcpcd", "../dhcpcd")
    self.install_file(
        self.files_path / "sysctl/30-skinkmax-net.conf", "usr/lib/sysctl.d"
    )
    # its name servers are DHCP's, PPP's the fixed ones
    self.install_file(self.files_path / "19-ppp-dns", "usr/lib/dhcpcd-hooks")
    self.install_file(self.files_path / "21-ppp-dns", "usr/lib/dhcpcd-hooks")
    self.install_file(
        self.files_path / "ppp-dns.sh",
        "usr/lib/skinkmax",
        name="ppp-dns",
        mode=0o755,
    )
    self.install_file(
        self.files_path / "ip-up.d.dns.sh",
        "etc/ppp/ip-up.d",
        name="50-ppp-dns.sh",
        mode=0o755,
    )
    # the time once there's a network, PPP's or eth0's
    self.install_file(
        self.files_path / "ntp-now.sh",
        "usr/lib/skinkmax",
        name="ntp-now",
        mode=0o755,
    )
    self.install_file(self.files_path / "30-ntp", "usr/lib/dhcpcd-hooks")
    self.install_file(
        self.files_path / "ip-up.d.ntp.sh",
        "etc/ppp/ip-up.d",
        name="60-ntp.sh",
        mode=0o755,
    )
    # and PPP to the MiSTer
    self.install_file("pppfresh", "usr/lib/skinkmax", mode=0o755)
    self.install_file(self.files_path / "mister", "etc/ppp/peers")
    self.install_service(self.files_path / "pppd", enable=True)
    # its users ended before it at shutdown
    self.install_file(
        self.files_path / "ppp-hangup.sh",
        "usr/lib/skinkmax",
        name="ppp-hangup",
        mode=0o755,
    )
    self.install_service(self.files_path / "ppp-hangup", enable=True)

    # the MiSTer's shared folder (its mount point is in skinkmax.conf)
    self.install_service(self.files_path / "mister-share", enable=True)

    # the mixer's volumes, kept over a restart
    self.install_file(
        self.files_path / "alsa-state.sh",
        "usr/lib/skinkmax",
        name="alsa-state",
        mode=0o755,
    )
    self.install_service(self.files_path / "alsa-state", enable=True)

    # sshd's host key: ed25519 alone, in place of openssh's service
    self.install_file(
        self.files_path / "ssh-hostkey.sh",
        "usr/lib/skinkmax",
        name="ssh-hostkey",
        mode=0o755,
    )
    self.install_file(self.files_path / "ssh-keygen", "usr/lib/dinit.d")

    # the kernel's log and the memory counters into the bring-up log
    self.install_file("bootlog", "usr/lib/skinkmax", mode=0o755)
    self.install_service(self.files_path / "bootlog", enable=True)

    # the core's watchdog, fed
    self.install_file("watchdog", "usr/lib/skinkmax", mode=0o755)
    self.install_service(self.files_path / "watchdog", enable=True)

    # the name: os-release (/etc/os-release links to it, tmpfiles
    # remaking the link each boot) and the banner above the login prompt,
    # which tmpfiles copies to /etc/issue when there's none
    self.install_file(self.files_path / "brand/os-release", "usr/lib")
    self.install_file(self.files_path / "brand/issue", "usr/share/base-files")
    # our repository: main tagged, its packages pinned (bash@skinkmax) over
    # Chimera's of the same name, user untagged; as chimera-repo-main has
    # Chimera's
    self.install_file(
        self.files_path / "apk/skinkmax-packages.rsa.pub", "usr/lib/apk/keys"
    )
    self.install_file(
        self.files_path / "apk/21-repo-skinkmax.list",
        "usr/lib/apk/repositories.d",
    )
    # fastfetch's settings and the skink for its logo
    self.install_file(
        self.files_path / "brand/config.jsonc", "etc/xdg/fastfetch"
    )
    self.install_file(
        self.files_path / "brand/skinkmax.txt", "usr/share/fastfetch/logos"
    )
