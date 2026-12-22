pkgname = "e2ep"
pkgver = "0.2.5"
pkgrel = 0
build_wrksrc = "cli"
build_style = "cargo"
make_build_args = [
    "--no-default-features",
    "--features=openssl,mcp",
]
make_install_args = [*make_build_args]
make_check_args = [*make_build_args]
hostmakedepends = ["cargo-auditable", "pkgconf"]
makedepends = ["openssl4-devel", "rust-std"]
depends = ["ca-certificates"]
pkgdesc = "Command-line client for the e2ePaste encrypted pastebin"
license = "MIT"
url = "https://github.com/bleach86/e2epaste"
source = f"{url}/archive/refs/tags/cli-v{pkgver}.tar.gz"
sha256 = "d150857b54d9abba0e682bdc08bc363837def21cc0a93b0b7e7d4d73cb865c0f"


def post_install(self):
    self.install_license("../LICENSE")
