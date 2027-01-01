# RDMA completion polling on Qwen4 35B

**[Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

[Model and baseline](../../models/qwen4-35b-a3b/) · [C++ transport patch](policy.patch) · [C++ reader](strix_ready.hpp) · [Eleven runs](runs.json)

**C++ led the first pass. Rust led the repeat.** The C++ burst ran at 125.84 and 123.66 tok/s. Rust reached 123.95 and 125.51 tok/s. Three controls ranged from 123.68 to 124.84 tok/s. The ordering changed, so the deployed preset keeps mode 0.

Use **0, 1, 3, 4 or 6** in this checkout. Modes 2 and 5 are historical controls from the [original experiment](https://github.com/kslive/strix-halo-tp/tree/584afea15dec56ac16a25a527279e187d4ee1fdf/experiments/rdma-ready). The C++ launcher rejects them. The recorded timings below belong to that experiment.

![Qwen4 35B RDMA polling results in two orders](../../assets/rdma-repeats.svg)

## Where the change runs

One rank waits for the other rank to make a buffer visible. The outer loop normally observes a monotonically increasing flag, checks its deadline and occasionally yields. Modes 1 and 2 run seven additional acquire loads with a CPU pause before returning to that loop. Both implementations have the same ordering and threshold check. The original Rust object used `no_std`. There is no interpreter or data marshalling in the wait loop.

| Mode | Change in the measured build |
| --: | :-- |
| 0 | Existing RX4 loop |
| 1 | C++ burst |
| 2 | Rust burst |
| 3 | Sample the clock every eighth empty poll during active spin |
| 4 | Mode 1 plus clock sampling |
| 5 | Mode 2 plus clock sampling |
| 6 | Change the yield mask from 63 to 255 when thread pinning succeeds |

The clock changes affect empty polls only. Every completion is processed. The data path and model configuration stay fixed. All 16 rank logs reported device windows. Counters recorded zero lost frames over the eight speed windows. The C++ and Rust bursts produced the same acquire-load and pause instructions in the measured x86-64 build. Scheduling and timing variation can change the ranking.

## Results

Ten single-client prompts, then the same ten in reverse. Each result contains 320 generated tokens. Pooled throughput divides total token intervals by total time between the first and last token of each request. Wins compare matching positions against mode 0, round 1. The peak column is the fastest individual request. Values are tok/s unless labelled otherwise.

| Mode | Round | Median | Pooled | Code | Prose | Peak | TTFT, ms | Wins |
| --: | --: | --: | --: | --: | --: | --: | --: | --: |
| 0 | 1 | 117.65 | **123.68** | 177.64 | 102.86 | 206.34 | 75.9 | — |
| 1 | 1 | 121.39 | **125.84** | 184.48 | 103.83 | 215.90 | 69.5 | 12/20 |
| 2 | 1 | 119.57 | **123.95** | 179.77 | 102.69 | 194.67 | 69.3 | 9/20 |
| 3 | 1 | 116.60 | **124.41** | 178.27 | 103.55 | 218.54 | 68.7 | 11/20 |
| 4 | 1 | 116.68 | **123.61** | 179.14 | 102.44 | 205.40 | 69.2 | 10/20 |
| 5 | 1 | 117.36 | **122.74** | 176.28 | 102.08 | 195.02 | 67.7 | 7/20 |
| 6 | 1 | 121.12 | **124.87** | 179.08 | 103.90 | 206.01 | 68.7 | 10/20 |
| 0 | 2 | 119.71 | **124.84** | 179.21 | 103.84 | 199.68 | 76.1 | — |
| 1 | 2 | 116.62 | **123.66** | 174.98 | 103.43 | 215.70 | 74.9 | 5/20 |
| 2 | 2 | 119.94 | **125.51** | 185.13 | 103.33 | 215.63 | 70.0 | 10/20 |
| 0 | 3 | 119.12 | **123.81** | 172.43 | 104.22 | 184.89 | 75.9 | — |

All 220 timed outputs matched the first control by task and position. This includes the 20 reference outputs. Three controls and the C++ repeat also ran structured output and quality checks. Enabling Rust at build time is required for 2 and 5. Confirm the logged mode on both ranks before accepting a measurement.

| Mode | Round | Formats | Direct | Thinking | Matches incl. warm-ups |
| --: | --: | --: | --: | --: | --: |
| 0 | 1 | 3/4 | 6/24 | 21/24 | 75/75 |
| 0 | 2 | 3/4 | 6/24 | 21/24 | 75/75 |
| 1 | 2 | 3/4 | 6/24 | 21/24 | 75/75 |
| 0 | 3 | 3/4 | 6/24 | 21/24 | 75/75 |

The last column counts identical outputs against the original run. A repeated mistake is a match. Formats, direct answers and thinking are scored independently.

## Reproduce

On each station, start in a clean checkout and use the [HIP prerequisites](../../docs/BUILD.md). Run these commands from the repository root.

~~~bash
bash experiments/rdma-ready/check.sh
cmake -S native -B native/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build native/build --parallel 4
ctest --test-dir native/build --output-on-failure
native/build/prepare --out work/ready gufo-rx4 muse
G=work/ready/gufo-rx4
P="$PWD/experiments/rdma-ready"
git -C "$G" apply --check "$P/policy.patch"
git -C "$G" apply "$P/policy.patch"
cp "$P/strix_ready.hpp" "$G/src/runtime/distributed/"
SRC_DIR="$PWD/work/ready" BUILD_DIR="$PWD/build/ready" bash tools/build.sh gufo-rx4
~~~

Follow the [Qwen4 weight preparation](../../models/qwen4-35b-a3b/) and [private control tunnel](../../docs/RUN.md). Choose the local RDMA device on each host. Start rank0 on A and rank1 on B. Match the mode on both. Preview the command by omitting `--run`.

~~~bash
export MODE=1
native/build/pair qwen4-35b-a3b "$RANK" \
  --root "$ROOT" --rail "$RAIL" --build "$PWD/build/ready" --policy "$MODE" --run
~~~

Look for `STRIX_RX <rank> <mode> <mask>` on each rank and `windows=device`. Run the [same client suite](../gufo-cover/) for every policy. A control on either side of the sweep helps separate changes from ordinary timing variation. Use `native/build/scores` to validate and recompute the included runs without model files.

The standalone checker validates 1,700 boundary conditions and 50,000 producer/consumer handshakes in C++. The model tests additionally exercised peer-visible writes over RDMA. To revert, select mode 0 or restore the original engine executable.
