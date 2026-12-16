#!/bin/sh
# The Griffon Legend, from ScummVM's freeware release, into
# /usr/share/games/griffon-legend: downloaded, checked and unpacked, unless it's
# there already

set -e

url=https://downloads.scummvm.org/frs/extras/Griffon%20Legend
dir=/usr/share/games/griffon-legend
zips="griffon-1.0.zip 0aad5fb10f51afb5c121cf04cc86539a6f0d89db85809f9e1767dfdc8d3191a4"

done=1
while read -r zip sum; do
	[ "$(cat "$dir/$zip.sha256" 2>/dev/null)" = "$sum" ] || done=
done <<EOF
$zips
EOF
[ -n "$done" ] && exit 0

mkdir -p /usr/share/games
tmp=$(mktemp -d /usr/share/games/.griffon-legend.XXXXXX)
trap 'rm -rf -- "${tmp:?}"' EXIT

mkdir "$tmp/game"
while read -r zip sum; do
	echo "griffon-legend: downloading $url/$zip"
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
echo "griffon-legend: The Griffon Legend is in $dir"
