pkgname = "micropython"
pkgver = "1.29.0"
pkgrel = 0
hostmakedepends = ["pkgconf", "python"]
makedepends = ["libffi8-devel", "musl-bsd-headers"]
pkgdesc = "Python for small machines"
license = "MIT"
url = "https://micropython.org"
source = f"https://github.com/micropython/micropython/releases/download/v{pkgver}/micropython-{pkgver}.tar.xz"
sha256 = "d925a7c664e79a2bdf3dfcb285ba5e2237041cc35a0bd4ee573b6c5711efeca0"
# its tests run the micropython just built, which runs only on the target
options = ["!check"]


# the Unix port's standard variant, as upstream builds it: its own line
# editor, mbedTLS, btree, threads, sockets, and ffi on the system's libffi;
# mip and ssl frozen in by mpy-cross, built for the build machine first.
# The GC finds the registers' pointers by setjmp (MICROPY_GCREGS_SETJMP,
# upstream's fallback): its RISC-V code reads register variables, which
# Clang leaves undefined, and mpy-cross's x86-64 code uses the frame
# pointer, which cbuild's flags keep. Left unstripped (STRIP=) for cbuild
# to strip
def build(self):
    env = {"MICROPY_GIT_TAG": f"v{pkgver}"}
    self.do(
        "make",
        f"-j{self.make_jobs}",
        "-C",
        "mpy-cross",
        "CC=clang",
        "CFLAGS_EXTRA=-DMICROPY_GCREGS_SETJMP=1",
        env=env
        | {
            "CFLAGS": self.get_cflags(target="host", shell=True),
            "LDFLAGS": self.get_ldflags(target="host", shell=True),
        },
    )
    sysroot = self.profile.sysroot
    self.do(
        "make",
        f"-j{self.make_jobs}",
        "-C",
        "ports/unix",
        "CC=" + self.get_tool("CC"),
        "LD=" + self.get_tool("LD"),
        "AR=" + self.get_tool("AR"),
        "SIZE=llvm-size",
        "STRIP=",
        "CFLAGS_EXTRA=-DMICROPY_GCREGS_SETJMP=1",
        env=env
        | {
            "PKG_CONFIG_LIBDIR": f"{sysroot}/usr/lib/pkgconfig",
            "PKG_CONFIG_SYSROOT_DIR": str(sysroot),
        },
    )


def install(self):
    self.install_bin("ports/unix/build-standard/micropython")
    self.install_license("LICENSE")
