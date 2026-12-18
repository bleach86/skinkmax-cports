pkgname = "zork"
pkgver = "0_git20251120"
pkgrel = 0
_commits = [
    "97b7b3d68c075dd9af7da499c3e9690ada3471fd",
    "3da9661098809788a99cef00f00c865c6c204f96",
    "3ec9ed412b5f3cafe65d83c727d07db1fe4a86a8",
]
# Frotz plays them
depends = ["frotz"]
pkgdesc = "Zork I, II and III, Infocom's text adventures"
license = "MIT"
url = "https://github.com/historicalsource"
# Infocom's source for each game, as Microsoft released it under the MIT
# license on 20 November 2025, with the story file each comes with
# (COMPILED/): Zork I release 119, Zork II release 63, Zork III release
# 25. The story files in /usr/share/games/zork; zork1, zork2 and zork3
# start them, saving in each player's ~/.local/share/zork
source = [
    f"{url}/zork{n}/archive/{c}.tar.gz>zork{n}-{c}.tar.gz"
    for n, c in zip("123", _commits)
]
source_paths = ["zork1", "zork2", "zork3"]
sha256 = [
    "06ae7ae8eda6022b6cc122ee202c56915c6312a7facac95785edf11ee2c5894d",
    "1cf8cf89d54ec8927e9a9086fde055d24da2c70be4106e770a04119e52b0e672",
    "f494517b6942acae2272b6322ba648b9f1a1c7a9ee496c1cce671786cf94875d",
]
# data, no tests
options = ["!check"]


def install(self):
    for n in ["1", "2", "3"]:
        self.install_file(
            f"zork{n}/COMPILED/zork{n}.z3", "usr/share/games/zork"
        )
        self.install_file(
            self.files_path / "zork", "usr/bin", mode=0o755, name=f"zork{n}"
        )
        self.install_file(
            self.files_path / f"zork{n}.desktop", "usr/share/applications"
        )
    self.install_license("zork1/LICENSE")
