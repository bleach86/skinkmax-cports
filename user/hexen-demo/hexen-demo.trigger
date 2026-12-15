#!/bin/sh
# Hexen's four-level demo, from id's release, into /usr/share/games/hexen:
# downloaded, checked and unpacked, unless it's there already

set -e

url=https://www.gamers.org/pub/idgames/idstuff/hexen/hexndemo.zip
sum=469ee3a254959d2fca624aec7391292fbd1ac3ebd9074b65f05cbc74de3c4572
dir=/usr/share/games/hexen

if [ -f "$dir/HEXEN.WAD" ] &&
	[ "$(cat "$dir/hexndemo.zip.sha256" 2>/dev/null)" = "$sum" ]; then
	exit 0
fi

mkdir -p /usr/share/games
tmp=$(mktemp -d /usr/share/games/.hexen-demo.XXXXXX)
trap 'rm -rf -- "${tmp:?}"' EXIT

echo "hexen-demo: downloading $url"
curl -fsSL --retry 3 -o "$tmp/hexndemo.zip" "$url"
echo "$sum  $tmp/hexndemo.zip" | sha256sum -c --quiet -
mkdir "$tmp/x"
bsdtar -xf "$tmp/hexndemo.zip" -C "$tmp/x"

mkdir -p "$dir"
for f in "$tmp"/x/*; do
	case "$f" in
	*.EXE) ;;
	*) install -m 644 "$f" "$dir/" ;;
	esac
done
echo "$sum" >"$dir/hexndemo.zip.sha256"
echo "hexen-demo: the Hexen demo is in $dir"
