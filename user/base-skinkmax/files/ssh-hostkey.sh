#!/bin/sh
# sshd's ed25519 host key, made if it's missing (the ssh-keygen service)
K=/etc/ssh/ssh_host_ed25519_key
[ -e "$K" ] || exec /usr/bin/ssh-keygen -q -t ed25519 -N "" -f "$K"
