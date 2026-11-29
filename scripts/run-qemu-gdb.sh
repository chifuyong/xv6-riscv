#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR"

if [[ $# -ge 1 ]]; then
  GDB_PORT="$1"
else
  GDB_PORT="$(make -s print-gdbport)"
fi

echo "=================================================="
echo " xv6 GDB port : ${GDB_PORT}"
echo " QEMU is paused, waiting for CLion 'Remote Debug'."
echo " Quit QEMU    : Ctrl-A, then X"
echo "=================================================="

exec make CPUS="${CPUS:-1}" GDBPORT="${GDB_PORT}" qemu-gdb
