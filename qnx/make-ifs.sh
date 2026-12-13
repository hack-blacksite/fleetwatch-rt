#!/bin/sh
# Build a bootable QNX 8.0 IFS for QEMU from the SDP's own sample
# buildfile + the FleetWatch fragment (qnx/buildfile).
#
# Run ONLY on a machine with QNX SDP 8.0 installed and sourced:
#     source ~/qnx800/qnxsdp-env.sh
#     sh qnx/make-ifs.sh
# Fail-closed: without qcc/mkifs or without an SDP sample buildfile it
# stops with the exact missing piece instead of fabricating an image.
set -eu
cd "$(dirname "$0")/.."
export FLEETWATCH_ROOT="$(pwd)"

command -v qcc >/dev/null 2>&1 || {
  echo "error: qcc not on PATH - install QNX SDP 8.0 (QNX Everywhere) and source qnxsdp-env.sh" >&2
  exit 2; }
command -v mkifs >/dev/null 2>&1 || {
  echo "error: mkifs not on PATH - source qnxsdp-env.sh from the SDP install" >&2
  exit 2; }
: "${QNX_TARGET:?error: QNX_TARGET unset - source qnxsdp-env.sh first}"

make qnx QNX_ARCH=x86_64

# The bootable base (procnto, startup, drivers, shell) must come from
# the SDP/BSP sample buildfiles shipped with the install; this repo
# only adds FleetWatch on top of it.
BASE=""
for cand in \
  "$QNX_TARGET/x86_64/boot/build/qemu-x86_64.build" \
  "$QNX_TARGET/x86_64/boot/build/bios.build" \
  "$QNX_TARGET/x86_64/boot/build/generic-x86_64.build"; do
  [ -f "$cand" ] && { BASE="$cand"; break; }
done
[ -n "$BASE" ] || {
  echo "error: no SDP sample buildfile found under $QNX_TARGET/x86_64/boot/build/ - list that directory and pass the right base buildfile" >&2
  ls "$QNX_TARGET/x86_64/boot/build/" >&2 || true
  exit 2; }

mkdir -p build/qnx-x86_64
# Fragment lines only (skip the fragment's own [image=] header block):
# append FleetWatch binaries + startup script to a copy of the base.
cp "$BASE" build/qnx-x86_64/fleetwatch.build
grep -v '^\[image=' qnx/buildfile | grep -v '^\[+compress\]' \
  >> build/qnx-x86_64/fleetwatch.build

mkifs -v build/qnx-x86_64/fleetwatch.build build/qnx-x86_64/fleetwatch.ifs
echo "OK: build/qnx-x86_64/fleetwatch.ifs"
echo "Run: qemu-system-x86_64 -kernel build/qnx-x86_64/fleetwatch.ifs -nographic -m 512"
