#!/bin/sh
# Tyrian 2.1, from its freeware release, into /usr/share/games/tyrian:
# downloaded, checked and unpacked, unless it's there already

set -e

url=https://camanis.net/tyrian/tyrian21.zip
sum=7790d09a2a3addcd33c66ef063d5900eb81cc9c342f4807eb8356364dd1d9277
dir=/usr/share/games/tyrian

if [ -f "$dir/tyrian1.lvl" ] &&
	[ "$(cat "$dir/tyrian21.zip.sha256" 2>/dev/null)" = "$sum" ]; then
	exit 0
fi

mkdir -p /usr/share/games
tmp=$(mktemp -d /usr/share/games/.tyrian-data.XXXXXX)
trap 'rm -rf -- "${tmp:?}"' EXIT

echo "tyrian-data: downloading $url"
curl -fsSL --retry 3 -o "$tmp/tyrian21.zip" "$url"
echo "$sum  $tmp/tyrian21.zip" | sha256sum -c --quiet -
mkdir "$tmp/x"
bsdtar -xf "$tmp/tyrian21.zip" -C "$tmp/x"

mkdir -p "$dir"
for f in "$tmp"/x/tyrian21/*; do
	case "$f" in
	*.exe | *.ovl) ;;
	*) install -m 644 "$f" "$dir/" ;;
	esac
done
echo "$sum" >"$dir/tyrian21.zip.sha256"
echo "tyrian-data: Tyrian 2.1 is in $dir"
