# Verified field predictions

**[Русский](README.ru.md) · [Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

The model can spend hundreds of steps writing near-identical records. This patch learns the relation between the input columns and the last confirmed output records, then proposes a short token block. The ordinary decoder checks every candidate against the target model and stops at the first mismatch. A proposal can be wrong.

The measurements below count total time from request to completion. The servers were warm, with one active request and the same weights and model settings in both versions. All transformation requests use temperature zero and disable prompt reuse. A is the previous profile. B adds [the field predictor](field_tokens.hpp). A positive time change means a slowdown.

<!-- fields-transfer -->
**DeepSeek V4.1 Flash** · Time for 12 transformations in new formats **69.31 → 60.54 s** (−12.66%). Time on 63 mixed prompts changed by −1.41%. All 107 outputs matched. Checks passed on 85/107.

**GLM-5.3 Flash** · Time for 12 transformations in new formats **115.92 → 104.20 s** (−10.11%). Time on 63 mixed prompts changed by −0.02%. All 107 outputs matched. Checks passed on 90/107.
<!-- /fields-transfer -->

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/field-time-small-vd59f73d392a8.svg">
  <img alt="Time to complete each group. Original formats, new formats, control prompts and mixed workloads." src="../../assets/field-time-va02f7399dedb.svg" width="100%">
</picture>

## What was checked

The [pattern finder](weave.hpp) searches for regular spans in confirmed text. It matches changing positions against the prompt. It needs three distinct anchors and rejects ambiguous bindings. Small categorical substitutions need repeated evidence. Unknown values stop the candidate. A short suffix is tokenized together with the proposed bytes to avoid splitting digits or changing a byte at the join. The token sequence and decoded prefix must agree before the draft can go to the model. The search reads at most 4,096 input tokens and 511 recent generated tokens plus the current anchor. No state persists across requests.

The first six tasks reuse the formats from [record-probe](../../native/cli/record-probe.cpp) with 68 records each. We froze the engine patches before creating [six new cases](heldout.hpp) for [field-probe](../../native/cli/field-probe.cpp). Each has 41 input records. They exercise Rust assertions with duplicate fields, reversed CMake arguments, reordered JSON, Cyrillic TOML, filtering and TypeScript type codes. The patch sees only tokens. It has no access to the fixtures or graders. Both studies include five further prompts per seed, covering tool use, filtering and two open completions. The mixed series has 56 regular and 7 additional cases, including longer input, reasoning and sampling.

The elapsed column sums all replies, including failed checks. Median decode uses the time between the first and last response tokens and excludes one-token replies. Open completions are checked for structure and length only. Matching digests cover visible output, tool payloads and reasoning. Equality also requires the same token count, finish, input, cache usage and grade. Agreement can preserve a mistake. These are paired observations on two hosts. They do not predict a speedup for arbitrary text or other sampling settings.

[Timing validator](series.hpp) · [Input and rejection tests](../../native/tests/check_field_tokens.cpp) · [CPU coverage probe](coverage.cpp)

<!-- fields-comparison -->
### DeepSeek V4.1 Flash

| Group | Passed | Tokens | Median decode, tok/s | Elapsed, s | Change |
|:--|--:|--:|--:|--:|--:|
| Original formats | 12/12 | 11063 | 92.36 → 109.55 | 129.24 → 108.83 | −15.79% |
| New formats | 10/12 | 5121 | 75.46 → 101.77 | 69.31 → 60.54 | −12.66% |
| Other prompts | 12/20 | 4209 | 65.20 → 64.93 | 87.46 → 88.41 | +1.08% |
| Mixed workloads | 51/63 | 13053 | 68.29 → 72.98 | 295.00 → 290.83 | −1.41% |

To check sensitivity, omit one task at a time across both runs and recompute the change in total time. The range shows how much the result depends on the task mix. The passed columns exclude failures in either version.

| Group | B faster | Passed time, s | Passed change | Omit one task |
|:--|--:|--:|--:|--:|
| Original formats | 6/12 | 129.24 → 108.83 | −15.79% | −19.46% … −11.27% |
| New formats | 10/12 | 58.44 → 51.86 | −11.26% | −16.27% … −9.13% |
| Other prompts | 8/20 | 74.03 → 74.54 | +0.68% | +0.49% … +1.74% |
| Mixed workloads | 35/63 | 282.87 → 278.68 | −1.48% | −1.66% … −0.50% |

| Case | Passed | Median decode, tok/s | Elapsed, s | Change | A → B | B → A |
|:--|--:|--:|--:|--:|--:|--:|
| form_binding | 2/2 | 76.91 → 105.28 | 24.06 → 17.82 | −25.92% | −26.31% | −25.53% |
| form_event | 2/2 | 113.80 → 113.60 | 13.06 → 13.14 | +0.63% | +0.20% | +1.05% |
| form_ledger | 2/2 | 109.72 → 109.63 | 20.49 → 20.57 | +0.39% | +0.69% | +0.10% |
| form_array | 2/2 | 107.91 → 108.18 | 24.07 → 24.13 | +0.27% | +0.06% | +0.47% |
| form_table | 2/2 | 74.43 → 109.30 | 30.38 → 21.12 | −30.48% | −30.43% | −30.52% |
| form_switch | 2/2 | 75.99 → 113.31 | 17.19 → 12.05 | −29.88% | −31.97% | −27.73% |
| form_rust | 2/2 | 74.66 → 75.35 | 16.53 → 16.35 | −1.12% | −1.52% | −0.72% |
| form_cmake | 2/2 | 74.66 → 101.32 | 15.35 → 11.50 | −25.07% | −26.16% | −23.96% |
| form_ordered | 2/2 | 107.85 → 108.50 | 12.83 → 12.70 | −0.98% | −3.52% | +1.63% |
| form_config | 0/2 | 84.01 → 108.47 | 10.87 → 8.68 | −20.16% | −21.17% | −19.15% |
| form_selected | 2/2 | 64.60 → 64.28 | 4.00 → 4.01 | +0.22% | −4.36% | +4.32% |
| form_schema | 2/2 | 75.47 → 104.59 | 9.74 → 7.30 | −25.01% | −27.00% | −22.99% |

| Group | Order | Seed | Passed | Elapsed, s | Change |
|:--|:--:|--:|--:|--:|--:|
| Original formats | AB | 7814 | 6/6 | 64.37 → 53.92 | −16.23% |
| Original formats | BA | 2197 | 6/6 | 64.87 → 54.92 | −15.35% |
| New formats | AB | 8372 | 5/6 | 34.66 → 29.73 | −14.24% |
| New formats | BA | 4573 | 5/6 | 34.65 → 30.81 | −11.08% |
| Mixed workloads | AB | 2659 | 29/35 | 189.35 → 184.76 | −2.42% |
| Mixed workloads | BA | 5827 | 22/28 | 105.65 → 106.07 | +0.40% |

### GLM-5.3 Flash

| Group | Passed | Tokens | Median decode, tok/s | Elapsed, s | Change |
|:--|--:|--:|--:|--:|--:|
| Original formats | 11/12 | 12889 | 59.14 → 71.68 | 210.09 → 194.27 | −7.53% |
| New formats | 8/12 | 6054 | 55.83 → 63.89 | 115.92 → 104.20 | −10.11% |
| Other prompts | 17/20 | 5366 | 64.94 → 64.81 | 132.24 → 132.28 | +0.03% |
| Mixed workloads | 54/63 | 13603 | 59.06 → 59.18 | 517.29 → 517.18 | −0.02% |

To check sensitivity, omit one task at a time across both runs and recompute the change in total time. The range shows how much the result depends on the task mix. The passed columns exclude failures in either version.

| Group | B faster | Passed time, s | Passed change | Omit one task |
|:--|--:|--:|--:|--:|
| Original formats | 10/12 | 189.22 → 173.47 | −8.32% | −9.34% … −4.70% |
| New formats | 9/12 | 73.07 → 68.40 | −6.39% | −13.29% … −6.98% |
| Other prompts | 9/20 | 110.28 → 110.29 | +0.01% | −0.04% … +0.13% |
| Mixed workloads | 31/63 | 492.89 → 492.76 | −0.03% | −0.11% … +0.08% |

| Case | Passed | Median decode, tok/s | Elapsed, s | Change | A → B | B → A |
|:--|--:|--:|--:|--:|--:|--:|
| form_binding | 2/2 | 57.45 → 66.36 | 34.41 → 30.15 | −12.38% | −12.67% | −12.08% |
| form_event | 2/2 | 55.95 → 65.88 | 28.90 → 24.94 | −13.71% | −11.18% | −16.04% |
| form_ledger | 1/2 | 81.83 → 81.84 | 41.60 → 41.51 | −0.22% | −0.09% | −0.35% |
| form_array | 2/2 | 84.46 → 84.31 | 33.54 → 33.53 | 0.00% | −0.07% | +0.06% |
| form_table | 2/2 | 60.10 → 60.39 | 42.62 → 42.43 | −0.45% | −1.63% | +0.75% |
| form_switch | 2/2 | 55.13 → 76.59 | 29.03 → 21.71 | −25.21% | −23.12% | −27.18% |
| form_rust | 2/2 | 60.28 → 60.23 | 23.42 → 23.48 | +0.26% | +0.33% | +0.18% |
| form_cmake | 0/2 | 53.45 → 69.71 | 21.41 → 16.93 | −20.96% | −22.63% | −19.35% |
| form_ordered | 2/2 | 80.14 → 80.11 | 27.58 → 27.60 | +0.07% | +0.15% | 0.00% |
| form_config | 0/2 | 46.89 → 54.32 | 21.43 → 18.88 | −11.93% | −13.41% | −10.58% |
| form_selected | 2/2 | 57.44 → 57.48 | 6.09 → 6.09 | −0.12% | −0.24% | −0.03% |
| form_schema | 2/2 | 46.52 → 70.35 | 15.97 → 11.23 | −29.69% | −32.99% | −26.21% |

| Group | Order | Seed | Passed | Elapsed, s | Change |
|:--|:--:|--:|--:|--:|--:|
| Original formats | AB | 7814 | 6/6 | 104.36 → 96.97 | −7.08% |
| Original formats | BA | 2197 | 5/6 | 105.73 → 97.30 | −7.97% |
| New formats | AB | 8372 | 4/6 | 56.21 → 49.79 | −11.41% |
| New formats | BA | 4573 | 4/6 | 59.71 → 54.41 | −8.88% |
| Mixed workloads | AB | 3767 | 30/35 | 350.66 → 350.84 | +0.05% |
| Mixed workloads | BA | 5947 | 24/28 | 166.63 → 166.34 | −0.17% |
<!-- /fields-comparison -->

## Reproduce the comparison

Start in the repository root on both Linux hosts. Follow [BUILD](../../docs/BUILD.md) and [RUN](../../docs/RUN.md) for the dependencies, weights and fabric settings. Use empty source and build directories. Run the CPU checks once.

~~~bash
cmake --build native/build --target prepare launch pair draft-probe record-probe field-probe check_field_tokens check_field_transfer pages
native/build/check_field_tokens
native/build/check_field_transfer
native/build/field-probe --check
native/build/record-probe --check-requests
native/build/field-probe --check-requests
native/build/pages --check
c++ -std=c++20 -O2 experiments/field-transfer/coverage.cpp -o native/build/field-coverage
native/build/field-coverage
~~~

The two `--check-requests` commands rebuild the 107 measured inputs per model offline and check their hashes and output budgets. Each hash includes the recorded model alias. A server using a different alias will produce different request hashes.

The coverage probe compares proposals with generated reference text on the CPU. It does not time the model. For the live comparison, start both ranks of one variant, send one command from the six probe lines and stop both ranks before the next start. Use AB for lines 1, 3 and 5 and BA for 2, 4 and 6. Drop the warm-up in each series. Set `PORT` and `model` to the endpoint on the first host. A different alias changes the request digest.

### DeepSeek V4.1 Flash

[deepseek.patch](deepseek.patch) · [deepseek.json](deepseek.json) · [56 engine pairs](results/deepseek.json) · The recorded alias is `deepseek41-q2-pair`.

~~~bash
set -eu
D="$PWD/experiments/field-transfer"
for v in A B; do
    export SRC_DIR="$PWD/work/deepseek-fields-$v"
    export BUILD_DIR="$PWD/build/deepseek-fields-$v"
    native/build/prepare --profile deepseek41-q2-pair --out "$SRC_DIR"
    g="$SRC_DIR/gufo-rx4"
    # Restore the original comparison by removing the later edit predictor on both builds.
    git -C "$g" apply --reverse --check "$D/../edit-cursor/deepseek.patch"
    git -C "$g" apply --reverse "$D/../edit-cursor/deepseek.patch"
    git -C "$g" apply --reverse --check "$D/../repeated-edits/deepseek.patch"
    git -C "$g" apply --reverse "$D/../repeated-edits/deepseek.patch"
    if [ "$v" = A ]; then
        git -C "$g" apply --reverse --check "$D/deepseek.patch"
        git -C "$g" apply --reverse "$D/deepseek.patch"
    fi
    bash tools/build.sh gufo-rx4
done
~~~

Start rank 0 first. Change `v` to select the build.

~~~bash
v=A
native/build/pair deepseek-v41-flash "$RANK" --root "$ROOT" --rail "$RAIL" \
    --build "$PWD/build/deepseek-fields-$v" --context 1048576 --read-slice 1 \
    --ds-width 2 --ds-ahead 4 --ds-split-ahead 2 --run
~~~

~~~bash
model=deepseek-v41-flash
family=deepseek
BIN=native/build
"$BIN/record-probe" "$PORT" "$model" "$family" 7814 warm form_binding form_event form_ledger form_array form_table form_switch flagged tools exclude en_sky ts_queue
"$BIN/record-probe" "$PORT" "$model" "$family" 2197 warm ts_queue en_sky exclude tools flagged form_switch form_table form_array form_ledger form_event form_binding
"$BIN/field-probe" "$PORT" "$model" "$family" 8372 warm form_rust form_cmake form_ordered form_config form_selected form_schema flagged tools exclude en_sky ts_queue
"$BIN/field-probe" "$PORT" "$model" "$family" 4573 warm ts_queue en_sky exclude tools flagged form_schema form_selected form_config form_ordered form_cmake form_rust
"$BIN/draft-probe" "$PORT" "$model" "$family" 2659 $(cat experiments/block-schedule/broad.txt)
"$BIN/draft-probe" "$PORT" "$model" "$family" 5827 $(cat experiments/verified-drafts/mirror.txt)
~~~

### GLM-5.3 Flash

[glm.patch](glm.patch) · [glm.json](glm.json) · [56 engine pairs](results/glm.json) · The recorded alias is `glm-pair`.

~~~bash
set -eu
D="$PWD/experiments/field-transfer"
for v in A B; do
    export SRC_DIR="$PWD/work/glm-fields-$v"
    export BUILD_DIR="$PWD/build/glm-fields-$v"
    native/build/prepare --profile glm-pair --out "$SRC_DIR"
    g="$SRC_DIR/laguna"
    if [ "$v" = A ]; then
        git -C "$g" apply --reverse --check "$D/glm.patch"
        git -C "$g" apply --reverse "$D/glm.patch"
    fi
    bash tools/build.sh gufo
    bash tools/build.sh laguna
done
~~~

Start rank 0 first. Change `v` to select the build.

~~~bash
v=A
native/build/launch glm53-flash "$ROLE" --root "$ROOT" --rail "$RAIL" \
    --build "$PWD/build/glm-fields-$v" --read-ahead read8 --run
~~~

~~~bash
model=glm-pair
family=glm
BIN=native/build
"$BIN/record-probe" "$PORT" "$model" "$family" 7814 warm form_binding form_event form_ledger form_array form_table form_switch flagged tools exclude en_sky ts_queue
"$BIN/record-probe" "$PORT" "$model" "$family" 2197 warm ts_queue en_sky exclude tools flagged form_switch form_table form_array form_ledger form_event form_binding
"$BIN/field-probe" "$PORT" "$model" "$family" 8372 warm form_rust form_cmake form_ordered form_config form_selected form_schema flagged tools exclude en_sky ts_queue
"$BIN/field-probe" "$PORT" "$model" "$family" 4573 warm ts_queue en_sky exclude tools flagged form_schema form_selected form_config form_ordered form_cmake form_rust
"$BIN/draft-probe" "$PORT" "$model" "$family" 3767 $(cat experiments/block-schedule/broad.txt)
"$BIN/draft-probe" "$PORT" "$model" "$family" 5947 $(cat experiments/verified-drafts/mirror.txt)
~~~
