pkgname = "xargon-data"
pkgver = "3.0"
pkgrel = 0
pkgdesc = "Xargon, Epic MegaGames' platformer: its three episodes' data"
license = "custom:xargon"
url = "https://classicdosgames.com/game/Xargon.html"
_files = "https://classicdosgames.com/files"
# The full game, its three episodes (version 3.0), as Allen Pilgrim made
# it freeware on 4 August 2008, from RGB Classic Games, where he released
# it, with his license for it
source = [
    f"{_files}/games/epic/Xargon_Commercial.zip",
    f"!{_files}/licenses/Kiloblaster_and_Xargon_Freeware_License.txt>xargon-license-{pkgver}.txt",
]
sha256 = [
    "16211df28b6b12822d6fc46e3f915ad0e55de07c656f72160e344f32a37f9c18",
    "9e9ff9499dac72bfe8ac01a8642484c8026a3c44e70deb6b7aa30e58373248a1",
]
# data alone: nothing to test
options = ["!check"]


def install(self):
    # The data, by the lowercase names the programs ask for; not the DOS
    # programs, their batch files, or the 1994 sales licence and order
    # forms the freeware licence replaces
    for f in sorted(self.cwd.iterdir()):
        ext = f.suffix.upper()
        if ext == ".EPC" or (
            len(ext) == 4 and ext[:3] == ".XR" and ext[3].isdigit()
        ):
            self.install_file(f, "usr/share/games/xargon", name=f.name.lower())
    self.install_license(
        self.sources_path / f"xargon-license-{pkgver}.txt", name="LICENSE"
    )
