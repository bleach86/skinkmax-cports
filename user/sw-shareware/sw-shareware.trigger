#!/bin/sh
# Shadow Warrior's shareware episode, from 3D Realms' release, into
# /usr/share/games/jfsw: downloaded, checked and unpacked, unless it's
# there already

set -e

url=https://www.gamers.org/pub/mirrors/ftp.3drealms.com/share/3dsw12.zip
sum=6e41b3769d0373fc160c2113469c6f8bc2932dc1a77b69c81c1bd9644a189a8f
dir=/usr/share/games/jfsw

if [ -f "$dir/SW.GRP" ] &&
	[ "$(cat "$dir/3dsw12.zip.sha256" 2>/dev/null)" = "$sum" ]; then
	exit 0
fi

mkdir -p /usr/share/games
tmp=$(mktemp -d /usr/share/games/.sw-shareware.XXXXXX)
trap 'rm -rf -- "${tmp:?}"' EXIT

echo "sw-shareware: downloading $url"
curl -fsSL --retry 3 -o "$tmp/3dsw12.zip" "$url"
echo "$sum  $tmp/3dsw12.zip" | sha256sum -c --quiet -
mkdir "$tmp/zip" "$tmp/x"
bsdtar -xf "$tmp/3dsw12.zip" -C "$tmp/zip"
# the installer's archive, itself a zip
bsdtar -xf "$tmp/zip/SWSW12.SHR" -C "$tmp/x"

mkdir -p "$dir"
for f in "$tmp"/x/*; do
	case "$f" in
	*.EXE) ;;
	*) install -m 644 "$f" "$dir/" ;;
	esac
done
echo "$sum" >"$dir/3dsw12.zip.sha256"
echo "sw-shareware: the Shadow Warrior shareware is in $dir"
