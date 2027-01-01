#!/bin/sh
# Run as a regular user with subordinate UID/GID ranges. Both ends of the
# virtual cable live inside this sandbox. No interface connects to the host.
set -eu
exec unshare --map-root-user --map-auto --net --mount --fork --pid --mount-proc /bin/sh -ec '
    mount --make-rprivate /
    mount -t tmpfs -o mode=755 tmpfs /run
    mount -t tmpfs -o mode=1777 tmpfs /tmp
    ip link set lo up
    ip netns add phone
    ip link add lan0 type veth peer name wifi0 netns phone
    ip addr add 192.168.77.2/24 dev lan0
    ip link set lan0 up
    ip -n phone link set lo up
    ip -n phone addr add 192.168.77.3/24 dev wifi0
    ip -n phone link set wifi0 up
    python3 -I -S tests/smb.py
'
