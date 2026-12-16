#!/bin/sh
# Mystery House, from ScummVM's freeware release, into
# /usr/share/games/mystery-house: downloaded, checked and unpacked, unless it's
# there already

set -e

url=https://downloads.scummvm.org/frs/extras/Mystery%20House
dir=/usr/share/games/mystery-house
zips="MYSTHOUS.zip ada412228a149394489b28c6c7f9ebab0722b52e04732fd0aa22949673cfa3a0"

done=1
while read -r zip sum; do
	[ "$(cat "$dir/$zip.sha256" 2>/dev/null)" = "$sum" ] || done=
done <<EOF
$zips
EOF
[ -n "$done" ] && exit 0

mkdir -p /usr/share/games
tmp=$(mktemp -d /usr/share/games/.mystery-house.XXXXXX)
trap 'rm -rf -- "${tmp:?}"' EXIT

mkdir "$tmp/game"
while read -r zip sum; do
	echo "mystery-house: downloading $url/$zip"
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
echo "mystery-house: Mystery House is in $dir"
