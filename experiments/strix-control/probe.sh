#!/usr/bin/env bash
# The bootstrap socket is bound to loopback by the base Strix patch.
set -euo pipefail
umask 077
[[ $# == 2 && $1 =~ ^[01]$ && $2 =~ ^(host|direct)$ ]] || {
    echo 'Usage: probe.sh 0|1 host|direct' >&2
    exit 2
}
root=$(cd -- "$(dirname -- "$0")/../.." && pwd -P)
probe=${BUILD_DIR:-"$root/build"}/strix/strix-dist-gpu-probe
[[ -x $probe ]] || { echo 'Build the GPU probe first' >&2; exit 1; }
: "${STRIX_RDMA_DEV:?Choose a local verbs device}"
: "${STRIX_RDMA_SGID_IP:?Set the local IPv4 address of the selected GID}"
export STRIX_RDMA_DEV STRIX_RDMA_SGID_IP
export HIP_VISIBLE_DEVICES=0 STRIX_RDMA_GID_INDEX=${STRIX_RDMA_GID_INDEX:-1}
export STRIX_RDMA_SPIN_US=220 STRIX_RDMA_INLINE_BYTES=0
export STRIX_RDMA_GPU_SLOT_MIB=2 STRIX_RDMA_GPU_DEPTH=4
export STRIX_PROBE_RENDEZVOUS=127.0.0.1:29781 STRIX_PROBE_SYNC=1
export STRIX_PROBE_PAUSE_US=0 STRIX_PROBE_ITERATIONS=240 STRIX_PROBE_LOAD=0
if [[ $2 == direct ]]; then
    export STRIX_PROBE_PATH=rdma-gpu STRIX_PROBE_RDMA_GPU=1
else
    export STRIX_PROBE_PATH=rdma STRIX_PROBE_RDMA_GPU=0
fi
exec "$probe" "$1" 64 4096 12288 16384 24576 32768 49152 98304 262144
