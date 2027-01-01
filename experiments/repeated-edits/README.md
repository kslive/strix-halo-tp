# Repeated edits with DeepSeek

**[Русский](README.ru.md) · [Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

[General API requests](#general-api-requests) · [How it works](#how-it-works) · [Reproduce the measurements](#reproduce-the-measurements)

When a model edits many similar lines, ordinary prompt lookup can copy each unchanged span but hits the same mismatch on every line. This experiment predicts those edits from changes that the model has already confirmed in the same response.

<!-- edit-results -->
**DeepSeek V4.1 Flash** · Time for 12 edits **108.14 → 84.61 s** (−21.76%). Time on 63 mixed prompts changed by −1.48%. All 85 outputs matched. Checks passed on 69/85.
<!-- /edit-results -->

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/edit-time-small-v99a335ec31b9.svg">
  <img alt="Time for six edit types. Each row covers two requests on the same scale." src="../../assets/edit-time-v6c5aebfbdce2.svg" width="100%">
</picture>

A uses [field prediction](../field-transfer/) and shared weight reads. B adds only the [new predictor](rewrite.hpp) and its [call site](deepseek.patch). We kept model weights, context size, the two hosts and sampling settings fixed. Time starts with a single request to a warm pair and ends with the completed response. A negative change means less time.

<!-- edit-table -->
| Group | Passed | Total seconds A → B | Change | AB | BA | Passing only | B faster |
|---|---:|---:|---:|---:|---:|---:|---:|
| Edits | 12/12 | 108.142 → 84.612 | −21.76% | −24.16% | −19.25% | −21.76% | 10/12 |
| Controls | 6/10 | 43.721 → 43.740 | +0.04% | −0.78% | +0.86% | −0.02% | 3/10 |
| Mixed prompts | 51/63 | 292.204 → 287.878 | −1.48% | −1.63% | −1.22% | −1.55% | 37/63 |
| All | 69/85 | 444.067 → 416.230 | −6.27% | −6.27% | −6.27% | −6.56% | 50/85 |

| Edit | Passed | Total seconds A → B | Change |
|---|---:|---:|---:|
| Swift · cases | 2/2 | 25.592 → 16.436 | −35.78% |
| Python · calls | 2/2 | 15.308 → 12.755 | −16.68% |
| TS · routes | 2/2 | 10.272 → 10.213 | −0.58% |
| SQL · table names | 2/2 | 23.623 → 18.369 | −22.24% |
| Russian labels | 2/2 | 18.782 → 12.831 | −31.68% |
| Kotlin · metrics | 2/2 | 14.564 → 14.008 | −3.82% |

Median time per edit 8.67 → 6.59 s. The median paired time change was −17.42%. Removing one edit type at a time gives total time changes from −24.55% to −17.41%. This range describes sensitivity to task selection.
<!-- /edit-table -->

AB runs the baseline first. BA runs it second, changes the input seed and reverses the order of the main cases. Each edit uses 33 generated lines with the prompt cache disabled and temperature zero. The [fixtures](changed.hpp) include lines and strings that must stay unchanged. There are only two observations per edit type. The combined time depends on this particular mix of prompts.

Matching covers the visible answer, reasoning digest, tool calls, length, stop condition and verdict. Matching includes errors from A. The 63 mixed prompts include seven extra tasks in AB. The main engine chart uses only the other 56 pairs. Its speed divides generated tokens by server decode time. This test makes no claim about startup time or general API throughput.

[85 client pairs](deepseek.json) · [56 engine pairs](results/deepseek.json) · [Reader and thresholds](measurements.hpp) · [Input checks](../../native/cli/edit-probe.cpp)

## General API requests

Repeating each of ten prompts twice showed no general speedup. The [paired API test](../edit-cursor/previous/deepseek-v41-flash.json) ran A first, then B. Across 20 answers of 320 tokens, the median after the first token went from **43.19 to 42.80 tok/s**. B was faster on 6 of 20 answers. Total time to the last token was 142.50 and 143.09 s. All 72 outputs matched. Both builds passed 3/4 smoke checks and 39/48 graded exercises.

## How it works

The lookup cursor anchors an alignment of up to 224 recently confirmed tokens against the input. The code accepts a short, unambiguous insertion, deletion or substitution only after two observations. It checks the neighboring tokens and rejects conflicting examples, including unchanged copies. It proposes at most the existing block budget. It runs only with unmodified greedy selection, outside stochastic sampling. The target model still verifies the draft. No rules or tokens persist across requests.

Every case must match. Edits must save more than 5% in both orders and on passing cases. Controls and mixed workloads each have a 2.5% slowdown limit, including a separate check on passing responses. Combined time must drop in both orders and on passing cases. These are engineering thresholds for this run. They do not guarantee identical outputs for every future prompt.

## Reproduce the measurements

Start in the repository root on both Linux hosts. Follow [BUILD](../../docs/BUILD.md) and [RUN](../../docs/RUN.md) for the toolchain, weights and network settings. Use fresh source and build directories. Run the offline checks on one machine.

~~~bash
cmake --build native/build --target prepare pair draft-probe edit-probe check_rewrite check_rewrite_context check_rewrite_bytes check_rewrite_study pages
native/build/check_rewrite
native/build/check_rewrite_context
native/build/check_rewrite_bytes
native/build/check_rewrite_study
native/build/edit-probe --check
native/build/edit-probe --check-requests
native/build/pages --check
~~~

~~~bash
set -eu
D="$PWD/experiments/repeated-edits"
for v in A B; do
    export SRC_DIR="$PWD/work/deepseek-edits-$v"
    export BUILD_DIR="$PWD/build/deepseek-edits-$v"
    native/build/prepare --profile deepseek41-q2-pair --out "$SRC_DIR"
    g="$SRC_DIR/gufo-rx4"
    # Restore the original comparison by removing the later edit predictor on both builds.
    git -C "$g" apply --reverse --check "$D/../edit-cursor/deepseek.patch"
    git -C "$g" apply --reverse "$D/../edit-cursor/deepseek.patch"
    if [ "$v" = A ]; then
        git -C "$g" apply --reverse --check "$D/deepseek.patch"
        git -C "$g" apply --reverse "$D/deepseek.patch"
    fi
    bash tools/build.sh gufo-rx4
done
~~~

Start one build on both ranks. Set `RANK`, `ROOT` and `RAIL` for your hosts. Use the same build on both machines.

~~~bash
v=A
native/build/pair deepseek-v41-flash "$RANK" --root "$ROOT" --rail "$RAIL" \
    --build "$PWD/build/deepseek-edits-$v" --context 1048576 --read-slice 1 \
    --ds-width 2 --ds-ahead 4 --ds-split-ahead 2 --run
~~~

Use one probe line per start, then stop both ranks. Run the first and third lines in AB order and the second and fourth in BA order. Exclude the warm-up in each series. Set PORT to the first host’s endpoint. The measured alias was deepseek41-q2-pair. A different alias changes the input hash.

~~~bash
model=deepseek-v41-flash
family=deepseek
BIN=native/build
"$BIN/edit-probe" "$PORT" "$model" "$family" 3481 warm sync_swift sync_python sync_routes sync_query sync_labels sync_events flagged tools exclude en_sky ts_queue
"$BIN/edit-probe" "$PORT" "$model" "$family" 7883 warm ts_queue en_sky exclude tools flagged sync_events sync_labels sync_query sync_routes sync_python sync_swift
"$BIN/draft-probe" "$PORT" "$model" "$family" 2659 $(cat experiments/block-schedule/broad.txt)
"$BIN/draft-probe" "$PORT" "$model" "$family" 5827 $(cat experiments/verified-drafts/mirror.txt)
~~~
