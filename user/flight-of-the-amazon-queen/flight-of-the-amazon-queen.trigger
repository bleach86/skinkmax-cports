#!/bin/sh
# Flight of the Amazon Queen, from ScummVM's freeware release, into
# /usr/share/games/flight-of-the-amazon-queen: downloaded, checked and unpacked, unless it's
# there already

set -e

url=https://downloads.scummvm.org/frs/extras/Flight%20of%20the%20Amazon%20Queen
dir=/usr/share/games/flight-of-the-amazon-queen
zips="FOTAQ_Talkie-original.zip a298e68243f18a741d4816ef636a5a77a1593816fb2c9e23a09124c35a95dfec"

done=1
while read -r zip sum; do
	[ "$(cat "$dir/$zip.sha256" 2>/dev/null)" = "$sum" ] || done=
done <<EOF
$zips
EOF
[ -n "$done" ] && exit 0

mkdir -p /usr/share/games
tmp=$(mktemp -d /usr/share/games/.flight-of-the-amazon-queen.XXXXXX)
trap 'rm -rf -- "${tmp:?}"' EXIT

mkdir "$tmp/game"
while read -r zip sum; do
	echo "flight-of-the-amazon-queen: downloading $url/$zip"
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
echo "flight-of-the-amazon-queen: Flight of the Amazon Queen is in $dir"
