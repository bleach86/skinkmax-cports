pkgname = "tcc"
_commit = "79ba990875c3c316f8cd06672896063e38f40887"
pkgver = "0.9.28_rc_git20261128"
pkgrel = 0
hostmakedepends = ["perl"]
depends = ["musl-devel"]
pkgdesc = "Tiny C Compiler"
license = "LGPL-2.1-or-later"
url = "https://repo.or.cz/tinycc.git"
source = f"https://github.com/TinyCC/tinycc/archive/{_commit}.tar.gz"
sha256 = "2f79bd82c93b3c5f6423ccc8f5865ca3c9f5068b1b72c378245cbf23644d7313"
# tests run the tcc just built, which runs only on the target; its own
# runtime library (usr/lib/tcc/libtcc1.a) belongs with it
options = ["!check", "!lintstatic"]


# tcc's Makefile compiles its runtime library (lib/) with the tcc it has
# just built; when cross compiling, that runs only on the target, so a
# RISC-V tcc that runs on the build machine, built from a copy of the
# sources (../tcc-host), compiles it instead, as XTCC. On the target, tcc
# looks for headers in its own directory and /usr/include, libraries in
# /usr/lib, and links with musl's dynamic linker
def configure(self):
    self.cp(".", "../tcc-host", recursive=True)
    with self.pushd("../tcc-host"):
        self.do("./configure", "--cc=clang")
    self.do(
        "./configure",
        "--prefix=/usr",
        "--cpu=riscv64",
        "--cc=" + self.get_tool("CC"),
        "--ar=" + self.get_tool("AR"),
        "--extra-cflags=" + self.get_cflags(shell=True),
        "--extra-ldflags=" + self.get_ldflags(shell=True),
        "--config-musl",
        "--sysincludepaths={B}/include:/usr/include",
        "--libpaths={B}:/usr/lib",
        "--crtprefix=/usr/lib",
        "--elfinterp=/usr/lib/ld-musl-riscv64.so.1",
    )


def build(self):
    with self.pushd("../tcc-host"):
        self.do("make", f"-j{self.make_jobs}", "riscv64-tcc")
    # c2str turns tcc's predefined macros into C while building, so it
    # runs on the build machine
    self.do("make", "c2str.exe", "CC=clang")
    xtcc = (
        f"{self.chroot_cwd.parent}/tcc-host/riscv64-tcc -nostdinc "
        f"-I{self.chroot_cwd}/include "
        f"-I{self.profile.sysroot}/usr/include"
    )
    self.do(
        "make",
        f"-j{self.make_jobs}",
        "XTCC=" + xtcc,
        f"XAR={self.chroot_cwd.parent}/tcc-host/riscv64-tcc -ar",
    )


def install(self):
    self.do("make", "install", f"DESTDIR={self.chroot_destdir}")


@split("devel")
def _(self):
    return ["usr/include", "usr/lib/libtcc.a"]
