#!/bin/sh
# Skink Max's CI set-up: Chimera's (setup-cbuild.sh: apk, the config,
# ccache), then no debug packages (skinkmax-packages has none), and, when
# SKINKMAX_SIGNING_KEY holds it, the real signing key in place of the key
# made for the run: etc/keys/skinkmax-packages.rsa, so the index is signed
# as the card's apk checks it (/usr/lib/apk/keys/skinkmax-packages.rsa.pub,
# base-skinkmax's), which it's checked against first.

set -e

sh .ci/setup-cbuild.sh

sed -i 's/^\[build\]$/[build]\nbuild_dbg = no/' etc/config.ini

# the published index's key, trusted for every run
cp user/base-skinkmax/files/apk/skinkmax-packages.rsa.pub etc/keys/

if [ -n "$SKINKMAX_SIGNING_KEY" ]; then
	echo "=> Setting up the signing key..."
	K=etc/keys/skinkmax-packages.rsa
	(umask 077 && printf '%s\n' "$SKINKMAX_SIGNING_KEY" > "$K")
	if ! openssl rsa -in "$K" -pubout 2>/dev/null | cmp -s - "$K.pub"; then
		echo "SKINKMAX_SIGNING_KEY isn't the key of base-skinkmax's skinkmax-packages.rsa.pub" >&2
		exit 1
	fi
	sed -i '/^\[signing\]/,$d' etc/config.ini
	printf '[signing]\nkey = skinkmax-packages.rsa\n' >> etc/config.ini
fi
