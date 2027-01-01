# GLM-5.4 · Vulkan tiles for sparse experts

**[Русский](README.ru.md) · [Home](../../README.md) · [Experiments](../../LAB.md) · [Archive](../../ARCHIVE.md) · [Models](../../MODELS.md)**

[Measurements](#measurements) · [Exchanging partial sums](#exchanging-partial-sums) · [Reproduction](#reproduction) · [Byte checks](#byte-checks)

**Archived configuration.** See the [earlier measurements and limits](../../ARCHIVE.md).

[Run the model](../../models/glm54-pair/) · [C++ selector](route_tiles.hpp) · [GPU patch](prefill.patch)

A 128-token microbatch sends eight routes per token to 256 experts. Each expert sees four rows on average. A workgroup covering 64 columns on the token axis spends most of its work on padding. The selector can use 32 × 16 (`routed`) or 64 × 16 (`wide`) for supported sparse multiplications on Strix Halo. It leaves the reduction width, expert IDs and quantized weights alone.

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/glm-input-small-ve60fa1900926.svg">
  <img alt="Processing one prompt of 7,375 tokens" src="../../assets/glm-input-v7cdf615cee0b.svg" width="100%">
</picture>

## Measurements

Each row uses the same two hosts and LoopAware IQ2 checkpoint. The first request after a separate warm-up asks for an invoice reference among 670 entries. No input tokens came from the prefix cache. The graph shows the time spent evaluating this prompt on the server. It excludes loading, HTTP latency and token generation. Percentages compare each run with the original 128-token microbatch. The chart uses one scale for all runs. The fastest measured input is highlighted.

<!-- ingest -->
| Microbatch | Tiles | Exchange | Input, s | Input tok/s | First token, s | Total, s | Lookup | Checks | Matched |
|--:|:--|:--|--:|--:|--:|--:|--:|--:|--:|
| 128 | off | default | 277.43 | 26.58 | 277.81 | 388.79 | 1/1 | 7/7 | 7/7 |
| 128 | routed | default | 247.30 | 29.82 | 247.68 | 354.64 | 1/1 | 7/7 | 7/7 |
| 512 | off | default | 151.95 | 48.53 | 152.32 | 260.67 | 1/1 | 7/7 | 7/7 |
| 512 | routed | default | 149.19 | 49.43 | 149.57 | 254.32 | 1/1 | 7/7 | 7/7 |
| 512 | wide | default | 147.00 | 50.17 | 147.37 | 252.30 | 1/1 | 7/7 | 7/7 |
| 512 | routed | chunk | 139.09 | 53.02 | 139.45 | 243.22 | 1/1 | 7/7 | 7/7 |
| 512 | routed | frames | 130.65 | 56.45 | 131.02 | 233.66 | 1/1 | 7/7 | 7/7 |
| 512 | wide | frames | 127.81 | 57.70 | 128.19 | 230.50 | 1/1 | 7/7 | 7/7 |
| 1024 | off | default | 131.95 | 55.89 | 132.41 | 240.68 | 1/1 | 7/7 | 7/7 |
| 2048 | off | default | 120.69 | 61.11 | 121.05 | 229.63 | 1/1 | 7/7 | 7/7 |
| 2048 | off | frames | 102.83 | 71.72 | 103.21 | 209.64 | 1/1 | 7/7 | 7/7 |
<!-- /ingest -->

### How much did the C++ changes save?

All percentages below compare **input time at the same microbatch**. Negative values mean the prompt finished sooner. The first comparison changes only the Vulkan tile. The second keeps that tile and changes the network transfer. The last compares the complete setting with the original code at that size. The percentages have different denominators. A dash means that setting stayed at its default. Each configuration has one timing sample, so small differences can be noise.

<!-- effects -->
| Microbatch | Tiles | Exchange | Tiles alone | Exchange alone | Combined at this size |
|--:|:--|:--|--:|--:|--:|
| 128 | routed | default | −10.86% | — | −10.86% |
| 512 | routed | default | −1.82% | — | −1.82% |
| 512 | wide | default | −3.26% | — | −3.26% |
| 512 | routed | chunk | −1.82% | −6.77% | −8.47% |
| 512 | routed | frames | −1.82% | −12.43% | −14.02% |
| 512 | wide | frames | −3.26% | −13.05% | −15.89% |
| 2048 | off | frames | — | −14.79% | −14.79% |
<!-- /effects -->

“First token” is the client time for this lookup. “Total” sums wall time across seven requests. Each run includes the lookup, two open responses required to reach 320 tokens and four short tasks. We check the length of the two open responses. For output agreement we compare hashes of the text and reasoning, tool-call counts, token and character counts, stop reason, grade and request identity against the first run with the same microbatch. Changing the microbatch itself can change an open response. Each row reports its own raw check count. Times are medians when the table includes multiple runs. A matching fingerprint on these requests cannot establish equivalence on all inputs.

[Measurements](prefill.json) · [Validation and tables](ingest.hpp) · [Chart code](plot.hpp)

## Exchanging partial sums

At a microbatch of 512, the two GPUs transfer 6 MiB per direction per reduction. The original implementation sends the BF16 payload one way, then the other. The `chunk` mode sends a 128 KiB frame in each direction and waits for both. In `frames` mode two 128 KiB frames can be in flight on each side. The sender reuses a region only after the network interface confirms its completion. Message ordering, encryption, precision and the summation order stay the same.

For an integrity check use `verify` on both hosts. It transfers each eligible payload a second time with the original method, checks every received byte and stops on a mismatch. This extra traffic is excluded from all timed comparisons. The [C++ schedule](duplex_window.hpp), [transport patch](frames.patch) and [boundary and failure tests](check_window.cpp) cover a single two-host link with the preset below. Restart **both** RPC processes whenever you change the exchange method. Mixing methods between hosts can stall an inference request.

## Reproduction

Follow the [model guide](../../models/glm54-pair/). The [combined patch](../../engines/llama-glm-gpu/engine.patch) already contains the tile code. The smaller [diff](prefill.patch) isolates it for review. Change the settings in all three shells before creating the argument arrays. Restart all roles for each value of `MODE`, `EXCHANGE` and `BATCH` in the table.

~~~bash
SET=loop-iq2
DRAFT=0
BATCH=128
MODE=off
EXCHANGE=default
wire=(--glm54-wire default --glm54-tiles "$MODE" --glm54-exchange "$EXCHANGE")
serve=(--glm54-upload paired --glm54-mode range --glm54-context 32768
       --glm54-kv q8_0 --glm54-ubatch "$BATCH" --glm54-cache 0)
~~~

On A, after the server is ready, run the following command. Run the selector test from the project root after preparing the two source trees.

~~~bash
native/build/draft-probe 8080 glm54-pair glm 78 warm locate py_cache en_sky tool schema caps calc

c++ -O3 -std=c++17 -Wall -Wextra -Werror -isystem work/llama-glm-gpu/ggml/include \
  experiments/expert-tiles/check_tiles.cpp -o native/build/check-tiles
native/build/check-tiles
c++ -O3 -std=c++17 -Wall -Wextra -Werror experiments/expert-tiles/check_window.cpp \
  -o native/build/check-frames
native/build/check-frames
c++ -O3 -std=c++17 -Wall -Wextra -Werror experiments/expert-tiles/audit_frames.cpp \
  -o native/build/audit-frames
native/build/audit-frames --self-test
~~~

The [selector tests](check_tiles.cpp) include unsupported layouts and malformed dimensions. The default is off. Both GPU processes must receive the same setting. The optional selector targets AMD UMA with KHR cooperative matrices. Single-token generation keeps its own path.

## Byte checks

The table covers both RPC logs from a separate run with `EXCHANGE=verify`. Counts and payload sizes are **per direction**. Only the first copy of each BF16 block contributes to the byte count. One row of 6,144 values occupies 12,288 bytes. Each prompt chunk triggers 211 reductions. Blocks of at most 128 KiB keep their original path and contribute no audit records. The warm-up is included in transport counts. The answer comparison excludes the warm-up.

| Microbatch | Checked reductions | Frames | Bytes | Matched answers |
|--:|--:|--:|--:|--:|
| 512 | 4642 | 155296 | 20262481920 | 7/7 |
| 2048 | 2321 | 155296 | 20262481920 | 7/7 |

Save a fresh log from each RPC process. Run the seven probes above once with the same warm-up. Check a 512-token run with `native/build/audit-frames 512 rank0.log rank1.log`. Use the rank number printed by the communicator. The [checker](audit_frames.cpp) validates event lengths, counters, order and presence on both sides. The engine compares bytes in memory before printing each event. The [counts and hashes](audits.json) cover only the ordered `STRIX_FRAMES` lines including LF, rank 0 first. They contain no tensor values.
