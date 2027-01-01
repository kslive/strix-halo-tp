# Direct RDMA between two Radeon 8060S GPUs

**[Русский](README.ru.md) · [Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

[Patch](control.patch) · [Control ring](strix_control_ring.hpp) · [Timing data](runs.json)

**12 KiB took 98.53 µs with direct transfers and 140.93 µs via host buffers.** Direct transfers won all four pairs at this size. At 96 KiB they took 17.75% longer. These are transfer times on one USB4 rail. No model was loaded, so this test cannot predict a token rate.

![Time saved by going direct, relative to host staging](../../assets/strix-rdma-v469555e5a629.svg)

## Timing by message size

All times are in microseconds. The [probe](https://github.com/hyukudan/strix-halo-engine-lab/blob/aeed68ca18aa906cbaa38cdaaacd51b7ad4a4d90/apps/dist_gpu_probe_main.cpp#L153) pairs the same iteration on both machines and takes the slower of the two measurements. Each cell below is the median of four run-level percentiles. Positive savings mean a lower median on the direct path. A win means a lower p50 in one adjacent pair of runs.

<!-- transfers -->
| Payload | Host p50 | Direct p50 | Time saved | Wins | Host p90 | Direct p90 |
| :-- | --: | --: | --: | --: | --: | --: |
| 64 B | 92.91 | 84.17 | +9.41% | 3/4 | 189.41 | 129.11 |
| 4 KiB | 128.45 | 80.37 | +37.43% | 3/4 | 232.51 | 92.87 |
| 12 KiB | 140.93 | 98.53 | +30.09% | 4/4 | 441.29 | 193.51 |
| 16 KiB | 144.56 | 126.38 | +12.58% | 4/4 | 458.12 | 564.20 |
| 24 KiB | 147.26 | 108.36 | +26.42% | 4/4 | 437.35 | 451.96 |
| 32 KiB | 223.10 | 161.82 | +27.47% | 2/4 | 444.29 | 1686.67 |
| 48 KiB | 148.28 | 143.38 | +3.30% | 3/4 | 180.64 | 556.24 |
| 96 KiB | 163.40 | 192.40 | -17.75% | 2/4 | 361.07 | 1321.87 |
| 256 KiB | 215.37 | 223.29 | -3.68% | 1/4 | 404.72 | 515.49 |
<!-- /transfers -->

At 32 KiB the drop in p50 hides an increase in p90 from 444 to 1,687 µs. A latency-sensitive decoder could pay for those stalls even when the typical transfer gets faster. Start with a matched decode test before changing a serving path.

## Why the control ring matters

The previous GPU path stopped when the device reported less than 64 bytes of inline capacity. A plain send cannot safely reuse a temporary header after posting. The [patch](control.patch) retains inline writes where supported. Otherwise the sender copies each 64-byte header or 8-byte grant to a registered slot. Each control write requests its own completion. Tagged completions return slots in order and never advance the payload sequence. The queue pair is destroyed before the storage is deregistered.

The [standalone C++ check](check.cpp) overwrites the original values and verifies 300,000 records, including wraparound, full queues and invalid completions. It runs in CTest on a CPU. Run `native/build/transfers` to regenerate the table.

## Build the probe

Use a fresh source directory on each Linux system. Follow the [native build](../../docs/BUILD.md) and [Strix prerequisites](../../engines/strix/#build-on-linux). The base patches bind bootstrap sockets to loopback. Apply this optional overlay after preparing the two repositories. Both systems need working verbs and GPU memory registration.

~~~bash
native/build/prepare strix strix-trellis
exp="$PWD/experiments/strix-control"
git -C work/strix apply --check "$exp/control.patch"
git -C work/strix apply "$exp/control.patch"
cp "$exp/strix_control_ring.hpp" work/strix/src/
ROCM_PATH=/opt/rocm JOBS=4 bash tools/build-strix.sh --gpu-probe
~~~

For a nonstandard installation, append the CMake options for your verbs include directory and library after `--gpu-probe`. The [build script](../../tools/build-strix.sh) checks both modified files against the tested source hashes. The probe does not require weights.

## Repeat the comparison

Choose the same physical rail on both sides. Export the local device name in `STRIX_RDMA_DEV` and the local IPv4 address associated with the selected GID in `STRIX_RDMA_SGID_IP`. Set `STRIX_RDMA_GID_INDEX` if it differs from 1. Use a private, authenticated bootstrap tunnel. The example uses SSH. Replace `NODE_A` with your own SSH alias.

~~~bash
# B, terminal 1
ssh -N -T -o ExitOnForwardFailure=yes -L 127.0.0.1:29781:127.0.0.1:29781 NODE_A

# A
bash experiments/strix-control/probe.sh 0 direct
# B, terminal 2
bash experiments/strix-control/probe.sh 1 direct
~~~

Run the [wrapper](probe.sh) on both sides with matching modes in order **host, direct, direct, host, direct, host, host, direct**. Check the path labels `rdma-host` and `gpu-direct` and compare the two ranks’ `pair_max_p50_us` and `pair_max_p90_us` for all nine sizes.

Each run used ten warm-ups and 240 timed exchanges per size, zero added pause and no synthetic memory load. Both ranks synchronized the iteration before timing and checked the received words afterwards. The eight runs passed 17,280 timed exchanges plus 720 warm-ups. [The data](runs.json) contains the two quantiles per run and size. It does not contain individual timings.

Strix is distributed under [Apache-2.0](../../LICENSES/strix/). See the [base changes and notices](../../engines/strix/#attribution).
