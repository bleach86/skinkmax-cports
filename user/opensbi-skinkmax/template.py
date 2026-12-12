# OpenSBI for Skink Max: our platform (files/skinkmax) with the machine's
# device tree built in, as fw_jump.bin for base-skinkmax's kernel.d hook to
# put the kernel behind; based on main/opensbi
pkgname = "opensbi-skinkmax"
pkgver = "1.9"
pkgrel = 3
archs = ["riscv64"]
build_style = "makefile"
make_build_args = [
    "PLATFORM=skinkmax",
    "PLATFORM_RISCV_XLEN=64",
    "LLVM=1",
    "FW_FDT_PATH=skinkmax.dtb",
]
make_use_env = True
hostmakedepends = ["bash", "dtc", "python"]
pkgdesc = "OpenSBI for Skink Max, with its device tree"
license = "BSD-2-Clause"
url = "https://github.com/riscv-software-src/opensbi"
source = f"{url}/archive/refs/tags/v{pkgver}.tar.gz"
sha256 = "f6c4985843d6d878b5b511d7d7a930b6b541d3d9305371f2d9780765428f66f4"
hardening = ["!int"]
# no test suite
options = ["!check", "!lto", "!strip", "!debug", "foreignelf"]


def post_extract(self):
    self.cp(self.files_path / "skinkmax", "platform", recursive=True)
    self.cp(self.files_path / "skinkmax.dts", ".")


def pre_build(self):
    self.do(
        "dtc",
        "-q",
        "-I",
        "dts",
        "-O",
        "dtb",
        "-o",
        "skinkmax.dtb",
        "skinkmax.dts",
    )


def install(self):
    instp = "build/platform/skinkmax/firmware"
    destp = "usr/lib/opensbi/skinkmax"
    self.install_file(f"{instp}/fw_jump.bin", destp, mode=0o644)
    self.install_file("skinkmax.dtb", destp, mode=0o644)
    self.install_license("COPYING.BSD")
