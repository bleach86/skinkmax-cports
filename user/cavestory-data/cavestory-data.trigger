#!/bin/sh
# Cave Story, from its freeware release (Aeon Genesis's English
# translation), into /usr/share/games/cavestory with NXEngine-evo's own
# data: downloaded, checked, its music and sounds taken out of
# Doukutsu.exe by nxextract, and added, unless it's there already.
# NXEngine-evo's files there are left as they are.

set -e

url=https://www.cavestory.one/downloads/cavestoryen.zip
sum=aa87fa30bee9b4980640c7e104791354e0f1f6411ee0d45a70af70046aa0685f
dir=/usr/share/games/cavestory

if [ -f "$dir/stage.dat" ] &&
	[ "$(cat "$dir/cavestoryen.zip.sha256" 2>/dev/null)" = "$sum" ]; then
	exit 0
fi

mkdir -p "$dir"
tmp=$(mktemp -d /usr/share/games/.cavestory-data.XXXXXX)
trap 'rm -rf -- "${tmp:?}"' EXIT

echo "cavestory-data: downloading $url"
curl -fsSL --retry 3 -o "$tmp/cavestoryen.zip" "$url"
echo "$sum  $tmp/cavestoryen.zip" | sha256sum -c --quiet -
mkdir "$tmp/x"
bsdtar -xf "$tmp/cavestoryen.zip" -C "$tmp/x"
(cd "$tmp/x/CaveStory" && /usr/lib/cavestory-data/nxextract >/dev/null)

# Every file of the game's data/, but where NXEngine-evo has its own
cd "$tmp/x/CaveStory/data"
find . -type d -exec install -d -m 755 "$dir/{}" \;
find . -type f | while read -r f; do
	[ -e "$dir/$f" ] || install -m 644 "$f" "$dir/$f"
done
echo "$sum" >"$dir/cavestoryen.zip.sha256"
echo "cavestory-data: Cave Story is in $dir"
