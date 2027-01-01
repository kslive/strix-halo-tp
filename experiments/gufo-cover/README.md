# Qwen4 35B · how many blocks should wait for the other GPU?

**[Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

[What the two groups do](#what-the-two-groups-do) · [Two-machine cost](#two-machine-cost) · [Reading the numbers](#reading-the-numbers) · [Reproduce](#reproduce)

[Model](../../models/qwen4-35b-a3b/) · [Incremental HIP patch](cover.patch) · [Long answers and 432 follow-up checks](long/) · [Measurements](runs.json) · [Report](../../native/src/trials.cpp)

**Halving the reader blocks raised pooled throughput from 124.33 to 126.17 tok/s (+1.48%).** Mode 4 won 22 of 40 requests across two matched rounds. On the ten prompts, omitting one prompt at a time leaves a gain of +1.02% to +2.07%. Code moved from 177.53 to 182.25 tok/s and prose from 103.63 to 104.69. These are short, 320-token responses.

![Qwen4 kernel comparison with paired prompt checks](../../assets/qwen4-kernels.svg)

The first sweep ran modes 0 through 6 in order. We repeated modes 4 and 6, then ran a second control. The first-round leader, mode 6, went from +2.27% to −0.96%. Mode 4 gained +1.58% and +1.38% in those same rounds. Disabling readers entirely lost 3.32% in the initial sweep. The [Q8 results](../q8-rows/) come from a separate binary with its own control.

| Mode | Round | Median | Pooled | Code | Prose | Peak | TTFT, ms | Wins |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 1 | 119.83 | **123.74** | 174.67 | 103.60 | 219.43 | 76.5 | — |
| 1 | 1 | 117.72 | **125.10** | 183.18 | 103.28 | 216.82 | 69.6 | 10/20 |
| 2 | 1 | 120.73 | **124.40** | 175.76 | 104.12 | 198.44 | 68.1 | 12/20 |
| 3 | 1 | 120.19 | **125.54** | 178.92 | 104.71 | 195.25 | 68.7 | 8/20 |
| 4 | 1 | 120.22 | **125.69** | 182.69 | 104.05 | 207.22 | 68.9 | 10/20 |
| 5 | 1 | 116.41 | **119.64** | 166.62 | 100.71 | 200.17 | 68.8 | 6/20 |
| 6 | 1 | 120.20 | **126.55** | 184.64 | 104.61 | 221.79 | 76.6 | 12/20 |
| 4 | 2 | 122.49 | **126.64** | 181.82 | 105.33 | 196.57 | 74.1 | 12/20 |
| 6 | 2 | 119.14 | **123.72** | 174.64 | 103.59 | 208.70 | 74.8 | 7/20 |
| 0 | 2 | 116.54 | **124.92** | 180.48 | 103.65 | 211.12 | 75.6 | — |

| Mode | Round | Smoke | Direct | Thinking | Visible matches to first control |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 1 | 3/4 | 6/24 | 21/24 | 75/75 |
| 6 | 1 | 3/4 | 6/24 | 21/24 | 75/75 |
| 4 | 2 | 3/4 | 6/24 | 21/24 | 75/75 |
| 6 | 2 | 3/4 | 6/24 | 21/24 | 75/75 |
| 0 | 2 | 3/4 | 6/24 | 21/24 | 75/75 |

The table includes every run with the full set of output checks. Across the complete sweep, **405/405** requests after the first control matched the corresponding reference outputs, including warm-ups.

## What the two groups do

After a rank sends its partial result, some GPU blocks wait for a completion signal and add the two contributions. Other blocks bring weight data for upcoming projections into cache during that wait. In one RX4 profile, 12,719 calls to `MsCoverKernel` accounted for 9.73% of summed GPU kernel time. That includes work overlapping communication. A shorter kernel can leave more weight reads for a later operation.

This [patch](cover.patch) changes how many blocks take each job. The peer buffer, completion signal, wire format, FP32 addition and ordering stay the same. The experiment is separate from the [side-stream prefetch test](../gufo-prefetch/). All runs keep the ordinary side-stream behavior.

| Mode | Blocks that wait and add | Blocks that prefetch |
| ---: | :-- | ---: |
| 0 | Existing limit of 16 | 40 |
| 1 | One | 40 |
| 2 | At most 4 | 40 |
| 3 | At most 2 | 16 |
| 4 | Original | 20 |
| 5 | Original | 0 |
| 6 | One up to 8,192 floats, otherwise at most 4 | 24 or 40 |

The baseline launches the lesser of 16 blocks and the number required for a single pass in vectors of four floats. The alternatives with a lower limit traverse the same elements with a larger number of passes per block. Mode 6 uses the first rule through 2,048 vectors and the second one above it.

## Two-machine cost

| Mode | Round | A, W | B, W | Pair, J/token | A, GiB | B, GiB | RX lost |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 1 | 116.9 | 109.8 | 1.879 | 17.01 | 16.99 | 0 |
| 1 | 1 | 112.5 | 109.6 | 1.820 | 17.04 | 17.00 | 0 |
| 2 | 1 | 114.6 | 109.5 | 1.847 | 17.04 | 16.98 | 0 |
| 3 | 1 | 116.5 | 110.3 | 1.859 | 17.03 | 17.00 | 0 |
| 4 | 1 | 116.6 | 110.5 | 1.854 | 16.93 | 17.03 | 0 |
| 5 | 1 | 112.4 | 107.8 | 1.885 | 17.01 | 16.96 | 0 |
| 6 | 1 | 119.0 | 111.5 | 1.869 | 17.05 | 17.02 | 0 |
| 4 | 2 | 119.1 | 111.2 | 1.866 | 16.96 | 17.05 | 0 |
| 6 | 2 | 117.1 | 111.0 | 1.891 | 17.02 | 16.97 | 0 |
| 0 | 2 | 118.0 | 109.6 | 1.876 | 17.02 | 17.00 | 0 |

These estimates use the APU power sensors during 20 requests, including time to first token. They exclude loading and warm-up. Each RDMA column includes both directions on that system. The counters cover the same transfers as seen from each end. [Sampling method, temperatures and limitations](../../bench/SENSORS.md)

## Reading the numbers

All model runs use two Radeon 8060S systems, the **standard** Qwen4-35B-A3B preset and a single stream. The [uncensored variant](../../models/qwen4-35b-a3b-uncensored/) has separate results. Each run starts a new pair of processes. The same [ten prompts](../../bench/prompts.json) run in forward and reverse order, with 320 generated tokens each.

The pooled rate divides the 6,380 inter-token intervals by the total time from first token to last. Code uses eight answers, English and Russian prose use twelve. TTFT is the median time to the first token. The [paired analysis](../../native/src/paired.cpp) compares identical prompt positions within a round. It combines each prompt's two times to count prompt wins. It also recomputes the gain after removing one prompt at a time.

The shorter runs cover speed and one warm-up. Full runs include four smoke checks, 24 direct and 24 thinking tasks, plus two additional warm-ups. Equality covers visible text and tool names and arguments, relative to the first control. Separate reasoning text was excluded. The public data contains match flags, with no raw prompts from users, completions or hashes.

## Reproduce

Use the [RX4 build environment](../../docs/BUILD.md) and [Qwen4 weights](../../models/qwen4-35b-a3b/weights.json) on each host. Each experiment has its own Gufo tree. The patch is incremental and the release presets stay unchanged.

~~~bash
native/build/prepare --out work/gufo-cover gufo-rx4 muse
git -C work/gufo-cover/gufo-rx4 apply --check "$PWD/experiments/gufo-cover/cover.patch"
git -C work/gufo-cover/gufo-rx4 apply "$PWD/experiments/gufo-cover/cover.patch"
SRC_DIR="$PWD/work/gufo-cover" BUILD_DIR="$PWD/build/gufo-cover" bash tools/build.sh gufo-rx4
~~~

Set up the two ranks, files, authentication and private transport described in [RUN](../../docs/RUN.md). Choose the same mode on both ranks. Use mode 0 for the control. Restart both processes between modes. The experimental launcher sets `STRIX_TP_COVER` and uses port 19561. The measured runs used a private authenticated tunnel for setup.

~~~bash
export MODEL=qwen4-35b-a3b MODE=4
args=(--root "$ROOT" --rail "$RAIL" --build "$PWD/build/gufo-cover" --experimental-cover "$MODE")
# A
native/build/launch "$MODEL" rank0 "${args[@]}" --run
# B once A is listening
native/build/launch "$MODEL" rank1 "${args[@]}" --run
~~~

For a speed-only run keep just the speed suite. Run the final command on any machine to inspect the published series. The local test harness checked equality using visible output and tool call fields before discarding them. The public C++ client saves measurements and verdicts.

~~~bash
OUT=$(mktemp -d "$ROOT/gufo-cover-${MODE}.XXXXXX")
for suite in smoke speed quality; do
    native/build/bench --model "$MODEL" --family qwen --suite "$suite" --port 19561 \
      --out "$OUT/$suite.jsonl"
done
native/build/report gufo-cover
~~~

Omit the alternate build path and the experimental flag to return to the regular RX4 command.
