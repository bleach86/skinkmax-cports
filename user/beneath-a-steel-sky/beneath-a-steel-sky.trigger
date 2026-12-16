#!/bin/sh
# Beneath a Steel Sky, from ScummVM's freeware release, into
# /usr/share/games/beneath-a-steel-sky: downloaded, checked and unpacked, unless it's
# there already

set -e

url=https://downloads.scummvm.org/frs/extras/Beneath%20a%20Steel%20Sky
dir=/usr/share/games/beneath-a-steel-sky
zips="bass-cd-1.2.zip 53209b9400eab6fd7fa71518b2f357c8de75cfeaa5ba57024575ab79cc974593"

done=1
while read -r zip sum; do
	[ "$(cat "$dir/$zip.sha256" 2>/dev/null)" = "$sum" ] || done=
done <<EOF
$zips
EOF
[ -n "$done" ] && exit 0

mkdir -p /usr/share/games
tmp=$(mktemp -d /usr/share/games/.beneath-a-steel-sky.XXXXXX)
trap 'rm -rf -- "${tmp:?}"' EXIT

mkdir "$tmp/game"
while read -r zip sum; do
	echo "beneath-a-steel-sky: downloading $url/$zip"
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
echo "beneath-a-steel-sky: Beneath a Steel Sky is in $dir"
