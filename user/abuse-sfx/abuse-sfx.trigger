#!/bin/sh
# Abuse's sound effects and music, from its 0.8 release, into
# /usr/share/games/abuse: downloaded, checked and unpacked, unless
# they're there already

set -e

url=http://abuse.zoy.org/raw-attachment/wiki/download/abuse-0.8.tar.gz
sum=0104db5fd2695c9518583783f7aaa7e5c0355e27c5a803840a05aef97f9d3488
dir=/usr/share/games/abuse

if [ -d "$dir/sfx" ] && [ -d "$dir/music" ] &&
	[ "$(cat "$dir/abuse-0.8.tar.gz.sha256" 2>/dev/null)" = "$sum" ]; then
	exit 0
fi

mkdir -p "$dir"
tmp=$(mktemp -d /usr/share/games/.abuse-sfx.XXXXXX)
trap 'rm -rf -- "${tmp:?}"' EXIT

echo "abuse-sfx: downloading $url"
curl -fsSL --retry 3 -o "$tmp/abuse-0.8.tar.gz" "$url"
echo "$sum  $tmp/abuse-0.8.tar.gz" | sha256sum -c --quiet -
mkdir "$tmp/x"
bsdtar -xf "$tmp/abuse-0.8.tar.gz" -C "$tmp/x" \
	abuse-0.8/data/sfx abuse-0.8/data/music

mkdir -p "$dir/sfx/voice" "$dir/music"
install -m 644 "$tmp"/x/abuse-0.8/data/sfx/*.wav "$dir/sfx/"
install -m 644 "$tmp"/x/abuse-0.8/data/sfx/voice/*.wav "$dir/sfx/voice/"
install -m 644 "$tmp"/x/abuse-0.8/data/music/*.hmi "$dir/music/"
echo "$sum" >"$dir/abuse-0.8.tar.gz.sha256"
echo "abuse-sfx: the sound effects and music are in $dir"
