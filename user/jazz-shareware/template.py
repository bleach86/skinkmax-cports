pkgname = "jazz-shareware"
pkgver = "1.0"
pkgrel = 0
pkgdesc = "Jazz Jackrabbit: Episode 1, Turtle Terror, the shareware episode"
license = "custom:jazz-shareware"
url = "https://slackware.uk/~urchlay/src"
# Epic MegaGames' shareware release, version 1.0 of August 1994, its 78
# files as released, from the mirror SlackBuilds.org's openjazz build
# downloads; its MD5 there, 48bc5ae9ac3d0bb3a45a8262f68bf78c, matches
source = f"{url}/jjrabbit.zip"
sha256 = "b35114020f278432e1f06fc92b76e168e058ea1aecdc4b00bca76ab78499d455"
# LICENSE.DOC, 1: online services may pass it on by modem, free of
# charge, with no files altered or removed: all of them, the DOS
# programs too
options = ["!check"]


def install(self):
    for f in sorted(self.cwd.iterdir()):
        self.install_file(f, "usr/share/games/openjazz")
    self.install_license("LICENSE.DOC")
