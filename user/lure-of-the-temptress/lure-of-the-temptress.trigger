#!/bin/sh
# Lure of the Temptress, from ScummVM's freeware release, into
# /usr/share/games/lure-of-the-temptress: downloaded, checked and unpacked, unless it's
# there already

set -e

url=https://downloads.scummvm.org/frs/extras/Lure%20of%20the%20Temptress
dir=/usr/share/games/lure-of-the-temptress
zips="lure-1.1.zip f3178245a1483da1168c3a11e70b65d33c389f1f5df63d4f3a356886c1890108"

done=1
while read -r zip sum; do
	[ "$(cat "$dir/$zip.sha256" 2>/dev/null)" = "$sum" ] || done=
done <<EOF
$zips
EOF
[ -n "$done" ] && exit 0

mkdir -p /usr/share/games
tmp=$(mktemp -d /usr/share/games/.lure-of-the-temptress.XXXXXX)
trap 'rm -rf -- "${tmp:?}"' EXIT

mkdir "$tmp/game"
while read -r zip sum; do
	echo "lure-of-the-temptress: downloading $url/$zip"
	curl -fsSL --retry 3 -o "$tmp/$zip" "$url/$zip"
	echo "$sum  $tmp/$zip" | sha256sum -c --quiet -
	mkdir "$tmp/x"
	bsdtar -xf "$tmp/$zip" -C "$tmp/x"
	# a zip holding one directory: what's in it
	set -- "$tmp"/x/*
	if [ $# -eq 1 ] && [ -d "$1" ]; then
		cp -R "$1"/. "$tmp/game/"
	else
		cp -R "$tmp"/x/. "$tmp/game/"
	fi
	rm -rf -- "${tmp:?}/x" "${tmp:?}/$zip"
	echo "$sum" >"$tmp/game/$zip.sha256"
done <<EOF
$zips
EOF

find "$tmp/game" -type d -exec chmod 755 {} +
find "$tmp/game" -type f -exec chmod 644 {} +
rm -rf -- "${dir:?}"
mv "$tmp/game" "$dir"
echo "lure-of-the-temptress: Lure of the Temptress is in $dir"
