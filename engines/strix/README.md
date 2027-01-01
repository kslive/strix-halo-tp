# Strix HIP · GPU transport and the MiniMax pilot

**[Home](../../README.md) · [Setup](../../docs/README.md) · [Models](../../MODELS.md) · [C++ & HIP](../../PATCHES.md) · [Experiments](../../LAB.md)**

**Archived configuration.** See the [earlier measurements and limits](../../ARCHIVE.md).

[Direct GPU transfers](../../experiments/strix-control/) · The optional C++ overlay supports devices with less than 64 bytes of inline capacity. It passed 17,280 timed exchanges on two Radeon 8060S GPUs. The results below cover the earlier host path.

## MiniMax M3.1 Flash

[Model and measurements](../../models/minimax-m31-flash/) · [Engine changes](engine.patch) · [Trellis settings](../strix-trellis/) · [Trellis patch](../strix-trellis/engine.patch) · [Build script](../../tools/build-strix.sh)

The MiniMax benchmark in the archive uses the [Vulkan pair](../llama-minimax/). This experiment builds a separate HIP implementation for EXL3 on gfx1151. The checks below cover the program and interconnect. Model throughput will need a separate run with the EXL3 weights.

## Changes in this build

| Code | Purpose |
|:---|:---|
| [HIP top-k](engine.patch#L1) | The same header is included by multiple translation units. Give its radix kernel internal linkage to avoid duplicate device stubs when linking the server. |
| [TCP listener](engine.patch#L15) and [RDMA setup](engine.patch#L29) | Bind the bootstrap sockets to IPv4 loopback on the listening rank. Forward them only through an authenticated channel. The verbs data path still uses the selected device. |
| [Tile selector](../strix-trellis/engine.patch#L1) and [tiled kernel](../strix-trellis/engine.patch#L36) | Apply the pinned Strix engine’s [own Trellis override](https://github.com/hyukudan/strix-halo-engine-lab/blob/aeed68ca18aa906cbaa38cdaaacd51b7ad4a4d90/support/trellis/wmma-tile-override.patch) with its [matching header](https://github.com/hyukudan/strix-halo-engine-lab/blob/aeed68ca18aa906cbaa38cdaaacd51b7ad4a4d90/src/core/trellis_wmma_tile.hpp) to the pinned Trellis tree. |

## Build on Linux

Use CMake 3.24 or newer, Ninja, a recent C++ compiler, ROCm with HIP and gfx1151 support, and the development package for libibverbs. The script builds the Trellis archive in the subdirectory expected by Strix before configuring the engine. Both [source revisions and patch hashes](../lock.json) are pinned. The script checks the five changed source files against the pair build.

~~~bash
native/build/prepare strix strix-trellis
ROCM_PATH=/opt/rocm JOBS=4 bash tools/build-strix.sh
~~~

Set `ROCM_PATH` to the actual ROCm root on each machine. For nonstandard verbs installations, pass `-DSTRIX_INFINIBAND_INCLUDE_DIR=...` and `-DSTRIX_IBVERBS_LIBRARY=...` as absolute paths to the script. The three executables appear in `build/strix`. Check their dynamic dependencies on both machines.

### Check the interconnect

Use a working private RDMA link with a matched GID on each side. The two endpoints can have different device names. Set `STRIX_RDMA_DEV` and `STRIX_RDMA_GID_INDEX` to the local values. In our tests a private mutually authenticated tunnel carried the control socket. The following SSH example provides loopback forwarding. Keep the tunnel up for the probe.

Set the following environment on **both** ranks before starting the probe to match the first condition. Set `STRIX_RDMA_SGID_IP` to the local IPv4 address associated with the selected GID on a loopback control connection. The test pair used GID index 1. Check the right GID for your machine.

~~~bash
export STRIX_RDMA_SPIN_US=220 STRIX_RDMA_INLINE_BYTES=0
export STRIX_PROBE_GAPS_US=0,500 STRIX_PROBE_GAP_BEFORE_EXCHANGE=1
export STRIX_PROBE_ITERATIONS=240
~~~

~~~bash
# On A
build/strix/strix-dist-tcp-probe rdma-listen 29761 64 4096 12288 24576 49152 98304 262144

# On B, terminal 1. Substitute your SSH host for NODE_A.
ssh -N -T -o ExitOnForwardFailure=yes -L 127.0.0.1:29761:127.0.0.1:29761 NODE_A

# On B, terminal 2
build/strix/strix-dist-tcp-probe rdma-connect 127.0.0.1 29761 64 4096 12288 24576 49152 98304 262144
~~~

## Latency on the pair

Both ranks passed the one-way check, which sends 200 messages in one direction and follows them with eight 64-byte or 6 MiB exchanges. Each measured cell uses 20 warm-ups, then 240 timed ping-pongs and symmetric exchanges with payload checks. Two trials per condition ran in opposite order. The TCP trial used the private forwarded connection. RDMA used the USB4 verbs device for data. The [probe source](https://github.com/hyukudan/strix-halo-engine-lab/blob/aeed68ca18aa906cbaa38cdaaacd51b7ad4a4d90/apps/dist_tcp_probe_main.cpp#L106) shows exactly what its timers cover.

Numbers below are in microseconds. The left number is the average of the two per-run median symmetric exchange times. The right number is the worse of the two per-run p99 values. RDMA settings are spin time in microseconds and inline limit in bytes.

| Mode | Gap | 12 KiB, p50 / p99 | 96 KiB, p50 / p99 | 256 KiB, p50 / p99 |
|:---|---:|---:|---:|---:|
| RDMA 220 / 0 | 0 µs | 72.7 / 398.5 | 92.1 / 125.3 | 140.2 / 395.3 |
| RDMA 220 / 0 | 500 µs | 134.5 / 73527.2 | 161.9 / 73698.9 | 202.2 / 75361.0 |
| RDMA 10 / 256 | 0 µs | 80.6 / 183.3 | 101.0 / 276.1 | 148.7 / 231.9 |
| RDMA 10 / 256 | 500 µs | 147.8 / 2106.9 | 167.3 / 75227.3 | 207.3 / 73498.9 |
| RDMA 0 / 0 | 0 µs | 79.4 / 207.6 | 99.8 / 127.0 | 148.5 / 194.5 |
| RDMA 0 / 0 | 500 µs | 148.7 / 75774.8 | 174.9 / 74416.8 | 208.2 / 71213.0 |
| TCP | 0 µs | 32.0 / 57.1 | 136.6 / 172.4 | 271.4 / 550.7 |
| TCP | 500 µs | 34.5 / 174.2 | 48.7 / 177.8 | 65.6 / 247.2 |

Back-to-back 96 KiB exchanges took **92.1 µs** at the median on RDMA with a 220 µs spin window. Inserting a 500 µs pause before each operation exposed stalls of over **70 ms** at p99. TCP kept the corresponding p99 below 0.18 ms. The two paths buffer messages differently, so a symmetric exchange can finish much sooner than a complete ping-pong. Use real decode measurements to choose between them.

To run the TCP control, substitute `listen` and `connect` for `rdma-listen` and `rdma-connect` and keep the tunnel. To inspect all seven message sizes, ping-pong latency and mean times from the [recorded measurements](transport.json), run `native/build/report strix`. The two repeated sweeps used RDMA 220 / 0, RDMA 10 / 256, RDMA 0 / 0 and TCP, then the reverse order.

## Attribution

The engine comes from [hyukudan/strix-halo-engine-lab](https://github.com/hyukudan/strix-halo-engine-lab/tree/aeed68ca18aa906cbaa38cdaaacd51b7ad4a4d90) and the decoder from [hyukudan/strix-trellis](https://github.com/hyukudan/strix-trellis/tree/a34516bf91b9c66166bf6d3678d10fc68d6c122c). Both use Apache-2.0. The [engine license and notices](../../LICENSES/strix/) and [Trellis license and NOTICE](../../LICENSES/strix-trellis/) accompany these changes. The model weights have separate terms.
