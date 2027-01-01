# GLM-5.3 Flash · splitting the last prompt block

**[Русский](README.ru.md) · [Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

[Timing and checks](#timing-and-checks) · [What happens on long prompts](#what-happens-on-long-prompts) · [The C++ change](#the-c-change) · [Sampling check](#sampling-check) · [Reproduce](#reproduce)

[Model](../../models/glm53-flash/)

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/prompt-time-small-va8b1619430c2.svg">
  <img alt="Prompt processing, time to first stream event and total elapsed time before and after the C++ change." src="../../assets/prompt-time-vefcdb0ec5c9e.svg">
</picture>

This test covers the feed-forward part of prompt processing. Both builds use two Strix Halo hosts, AJ-IQ2_XXS weights and [the same draft verifier](../verified-drafts/glm.patch). A is the previous build. B adds [the patch](interval.patch) and [the layout](row_interval.hpp).

## Timing and checks

<!-- prompt-times -->
| Requests | Passed | Prefill, s | To first event, s | End to end, s |
|---|---:|---:|---:|---:|
| A → B | 23/28 | 48.93 → 46.60 | 66.58 → 64.23 | 166.87 → 163.59 |
| B → A | 24/28 | 49.33 → 46.46 | 67.17 → 64.30 | 166.67 → 163.62 |
| Main | 47/56 | 98.25 → 93.06 | 133.75 → 128.54 | 333.54 → 327.20 |
| Passing only | 47/47 | 92.07 → 87.37 | 126.67 → 121.95 | 309.12 → 303.27 |
| Changed blocks | 27/30 | 84.52 → 79.44 | 117.26 → 112.15 | 179.36 → 173.76 |
| Unchanged path | 20/26 | 13.73 → 13.63 | 16.50 → 16.39 | 154.18 → 153.44 |
| Additional | 7/7 | 105.95 → 106.95 | 106.45 → 107.46 | 178.96 → 180.03 |
| All | 54/63 | 204.20 → 200.01 | 240.20 → 235.99 | 512.50 → 507.24 |

Time saved on the 56 main requests with 95% intervals by task. Prefill 5.28% [2.90% … 9.77%], first event 3.90% [2.40% … 5.91%], end to end 1.90% [1.19% … 2.75%].
<!-- /prompt-times -->

Each row totals both builds on a matched group of requests. The groups overlap. A → B and B → A denote launch order. Times always show A first. Main contains 28 tasks in both orders. Passing only keeps their successful answers. The seven additional cases include long inputs and longer generations. The warm-up and model load are excluded. The first stream event can precede visible text. The 95% intervals come from 10,000 resamples of the 28 task pairs, keeping both orders together.

The comparison checks the request, answer and reasoning hashes, generated token count, tool count, stop reason and verdict. An identical wrong answer stays wrong. See [main](results/glm.json) and [additional](depth/glm.json) observations.

## What happens on long prompts

One long case took more time on B in the first order. We repeated it and a second case, starting B first, then added a lookup above 100,000 tokens. The first two rows are the original observations from the seven additional cases. Only the last three [comparisons](tails/glm.json) are new. Each is a single measurement per build. Neither time distribution nor a long-context speed guarantee can be inferred from them.

<!-- prompt-tail -->
| Request | Order | Input tokens | Test | Prefill, s | To first event, s | End to end, s |
|---|---|---:|---|---:|---:|---:|
| archive | AB | 27288 | Pass | 43.37 → 43.20 | 43.47 → 43.30 | 43.64 → 43.47 |
| deep | AB | 36856 | Pass | 59.05 → 60.81 | 59.07 → 60.82 | 62.76 → 64.58 |
| deep | BA | 36856 | Pass | 58.99 → 57.85 | 59.01 → 57.87 | 62.72 → 61.56 |
| archive | BA | 27288 | Pass | 43.50 → 42.73 | 43.60 → 42.83 | 43.77 → 43.02 |
| warehouse | BA | 130001 | Pass | 216.11 → 210.26 | 216.27 → 210.41 | 216.47 → 210.62 |
<!-- /prompt-tail -->

At 36,856 tokens B took 1.76 s longer on input in the first order and saved 1.14 s in the second. At 27,288 tokens B took less time in both. The client in one earlier attempt could run only the first two tasks. That attempt had no matched control. We restarted both builds with the client that supports all three and kept only the complete comparison.

## The C++ change

Previously the two GPUs divided rows when the block length was a multiple of 512. They both processed the whole block for other lengths. B keeps that aligned path intact. For a partial block with at least 64 rows, both GPUs now process half the rows, rounding up. A single shared middle row covers odd lengths. Both GPUs keep the first rank’s result for that row. This produces equal transfer sizes without padding. A field in the peer handshake prevents a mismatch in collective counts.

The last two positions sit outside the main prefill blocks. The subset is selected by the remainder of (prompt tokens − 2) divided by 4096. Only the paired expert path changes. The tokenizer, sampler, attention and weights stay the same.

## Sampling check

<!-- prompt-modes -->
| Model | Mode | Identical | Passed | Hit cap | Tokens | Decode, tok/s | Elapsed, s |
| :-- | :-- | --: | --: | --: | --: | --: | --: |
| [GLM-5.3 Flash](sampling/glm.json) | D | 32/32 | 30/32 | 2 | 12160 | 36.98 → 36.94 | 361.86 → 358.42 |
| [GLM-5.3 Flash](sampling/glm.json) | L | 6/6 | 4/6 | 0 | 1013 | 47.79 → 47.60 | 27.37 → 26.68 |
| [GLM-5.3 Flash](sampling/glm.json) | H | 6/6 | 5/6 | 0 | 1011 | 47.71 → 47.79 | 27.48 → 26.53 |
| [GLM-5.3 Flash](sampling/glm.json) | T | 4/4 | 3/4 | 0 | 812 | 46.19 → 46.11 | 22.38 → 21.90 |
| [GLM-5.3 Flash](sampling/glm.json) | R | 4/4 | 4/4 | 0 | 449 | 48.52 → 48.07 | 13.11 → 12.67 |
| [GLM-5.3 Flash](sampling/glm.json) | all | 52/52 | 46/52 | 2 | 15445 | 38.80 → 38.75 | 452.19 → 446.21 |
<!-- /prompt-modes -->

The [52 comparisons](sampling/glm.json) use separate builds with matching random initial states. D uses the default SDK request. L and H select low and high reasoning. T and R are additional diagnostics. The two test patches only fix initialization for the paired tests. They are excluded from the served binaries and profile. See [modes and request builder](../../native/cli/paired-probe.cpp).

## Reproduce

Build the [native tools](../../docs/BUILD.md) and follow the [Laguna setup](../../docs/RUN.md). Run from the repository root on both hosts. Use fresh directories. Both builds below remove later changes to isolate prompt partitioning. For daily use, build the [current profile](../verified-drafts/) with all its patches.

~~~bash
set -eu
D="$PWD/experiments/prompt-partition"
for v in A B; do
    export SRC_DIR="$PWD/work/prompt-$v"
    export BUILD_DIR="$PWD/build/prompt-$v"
    native/build/prepare --profile glm-pair --out "$SRC_DIR"
    g="$SRC_DIR/laguna"
    git -C "$g" apply --reverse --check "$D/../field-transfer/glm.patch"
    git -C "$g" apply --reverse "$D/../field-transfer/glm.patch"
    git -C "$g" apply --reverse --check "$D/../striped-load/stripes.patch"
    git -C "$g" apply --reverse "$D/../striped-load/stripes.patch"
    if [ "$v" = A ]; then
        git -C "$g" apply --reverse --check "$D/interval.patch"
        git -C "$g" apply --reverse "$D/interval.patch"
    fi
    bash tools/build.sh gufo
    bash tools/build.sh laguna
done
native/build/check_row_interval
native/build/check_prompt_time
native/build/pages --check
~~~

Choose rank0 on the first host, rank1 on the second. Start both ranks with A and then B for the first set. Reverse the order for the next set. Use a fresh process in every pass.

~~~bash
v=A
native/build/launch glm53-flash "$ROLE" --root "$ROOT" --rail "$RAIL" \
  --build "$PWD/build/prompt-$v" --read-ahead read8 --run
~~~

Use the actual server port on the first host. Run the line for the current dataset.

~~~bash
p=native/build/draft-probe
"$p" "$PORT" glm-pair glm 3767 $(cat experiments/block-schedule/broad.txt)
"$p" "$PORT" glm-pair glm 5947 $(cat experiments/verified-drafts/mirror.txt)
~~~

To repeat the two longest requests with the original input and add the warehouse lookup, start B before A. Use this same command on both launches.

~~~bash
native/build/draft-probe "$PORT" glm-pair glm 3767 warm deep archive warehouse
~~~

For the sampling comparison alone, use fresh directories per order and insert the corresponding test patch in both builds before compiling Laguna. Use `git -C "$g" apply "$D/test-1097.patch"` in A → B and [test-4169.patch](test-4169.patch) in B → A. [The first patch](test-1097.patch) and the second only change unseeded initialization.

~~~bash
p=native/build/paired-probe
"$p" --check
"$p" "$PORT" glm-pair glm 2933 $(cat experiments/block-schedule/sdk.txt)
"$p" "$PORT" glm-pair glm 4729 $(cat experiments/block-schedule/sdkback.txt)
~~~
