# DeepSeek V4.1 Flash · draft width and GPU kernels

**[Русский](README.ru.md) · [Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

[Long answers](#long-answers) · [Short answers](#short-answers) · [What runs on each GPU](#what-runs-on-each-gpu) · [Reproduce](#reproduce)

[Model](../../models/deepseek-v41-flash/) · [GPU profile](../deepseek-pair/) · [Short answers](#short-answers) · [Reproduce](#reproduce)

**45.72 tok/s on long answers.** The same twelve prompts ran twice per policy on two Radeon 8060S GPUs. With adaptive draft width, all 12 code answers passed 50 tok/s. All 12 prose answers were faster than their controls, but none reached 50.

![Decode speed on 12 long tasks](../../assets/ds-holdout-v0f466fbdac18.svg)

## Long answers

<!-- holdout -->
| Tasks | Default | Adaptive | Change | Faster | At least 50¹ |
|:--|--:|--:|--:|--:|--:|
| All prompts | 44.88 | **45.72** | +1.87% | 20/24 | 12 → 12 |
| Code | 61.22 | **61.75** | +0.87% | 8/12 | 12 → 12 |
| Prose | 35.42 | **36.29** | +2.45% | 12/12 | 0 → 0 |
<!-- /holdout -->

¹ Number of individual answers at or above 50 tok/s, before → after. Speeds are pooled decode rates. For each answer we count the 1,023 tokens after the first and divide their sum by total time between first and last token. Loading, warm-up and prompt processing are excluded. [Prompts and 48 measurements](holdout.json)

The test uses UD-Q2_K_XL with a 1,048,576-token limit, a single greedy stream and thinking off. The prompts are short. The context limit describes capacity. The [long-context retrieval test](../../models/deepseek-v41-flash/retrieval.json) measures a different workload.

Each policy saw six code and six prose tasks once forward and once in reverse. The control ran first in the forward pass and last in the reverse pass. All 24 pairs matched by output digest. Adaptive width won on both passes for 9 of 12 prompts and on total time for 10 of 12. This measures reproducibility on the selected tasks. It does not grade the answers.

### How width changes

DSpark proposes up to five tokens. [Policy 2](../deepseek-pair/strix_width.hpp) uses confidence and the estimated cost of verifying each prefix to decide how many to send to the target. For every extra millisecond, it asks for 0.037 additional expected tokens. The target still verifies each proposal. This decision applies to greedy TP2 cycles with learned confidence. The stochastic path is unchanged.

## Short answers

For each policy, compare an optional kernel with the default kernel on the same batch. Read the rates in tok/s. The column **Faster** counts paired wins. Each 320-token answer contributes 319 timed tokens. [Order, flags, endpoints and digests](streams.json)

### Repeat in both orders

<!-- short-repeat -->
| Width policy | Kernel | All | Code | Prose | Change¹ | Faster |
|:--|:--|--:|--:|--:|--:|--:|
| Stock | Default | **42.72** | 58.88 | 36.12 | — | — |
| Stock | Q8 in place | **42.55** | 59.38 | 35.79 | -0.41% | 14/20 |
| Stock | Experts 1 | **42.73** | 59.32 | 36.02 | +0.02% | 11/20 |
| Stock | Experts 2 | **42.29** | 59.30 | 35.50 | -1.03% | 10/20 |
| Adaptive | Default | **43.13** | 58.02 | 36.83 | — | — |
| Adaptive | Q8 in place | **43.25** | 58.22 | 36.92 | +0.28% | 14/20 |
| Adaptive | Experts 1 | **43.42** | 58.66 | 37.01 | +0.67% | 14/20 |
| Adaptive | Experts 2 | **43.36** | 58.71 | 36.93 | +0.54% | 14/20 |
<!-- /short-repeat -->

¹ Change against the **default kernel in the same width group**. We ran each configuration twice, reversing both the prompt order and the order of the eight configurations. Every row covers 20 answers, with 8 code and 12 prose. The controls in this repeat use the same binary as the candidates.

With the original kernels, adaptive draft selection increased pooled throughput by **0.95%**. Prose gained 1.96% and code lost 1.45%. Both improved on the longer set.

Under adaptive drafting, the first expert schedule added **0.67%**. It won all eight code pairs and six of the twelve prose pairs. The same six code answers reached 50 tok/s before and after the change. The fastest prose answer with this schedule reached 40.80 tok/s.

With the original draft policy, Q8 prefetch won 14 of 20 pairs. A few slower answers dragged pooled throughput down by 0.41%. The second expert schedule even changed the direction of its effect between draft policies. Small differences like these need repeats on other tasks.

<details>
<summary>First sweep · six profiles and ten prompts per profile</summary>

<!-- short-sweep -->
| Width policy | Kernel | All | Code | Prose | Change¹ | Faster |
|:--|:--|--:|--:|--:|--:|--:|
| Stock | Default | **42.31** | 58.64 | 35.68 | — | — |
| Stock | Q8 in place | **42.79** | 59.11 | 36.14 | +1.14% | 5/10 |
| Stock | Q8 repacked | **41.57** | 58.79 | 34.78 | -1.74% | 5/10 |
| Adaptive | Default | **43.55** | 58.55 | 37.20 | — | — |
| Adaptive | Q8 in place | **43.36** | 58.58 | 36.96 | -0.44% | 4/10 |
| Adaptive | Q8 repacked | **43.06** | 58.56 | 36.60 | -1.14% | 3/10 |
<!-- /short-sweep -->

The earlier build had the projection changes only. The repacked version used 1,684,537,344 extra bytes per GPU and lost throughput with both width policies. We left it out of the repeat.

</details>

## What runs on each GPU

| Launcher option | Work |
|:--|:--|
| `--ds-dense 1` | Read Q8_0 in place and prefetch weights for selected widths of the attention output and query projections. |
| `--ds-dense 2` | Keep a second copy of selected Q8_0 weights with four adjacent rows interleaved. |
| `--ds-experts 1` | Use grouped kernels where timings improved across all four timed routing patterns. |
| `--ds-experts 2` | Widen that selection based on the two mixed routing patterns. |

All switches default to 0. The [projection schedule](strix_schedule.hpp) checks the three local shapes. In this quantization, 27 layers use Q8_0 for those weights and 13 use Q6_K. We tested Q6_K separately and kept its stock runtime path. The [expert selector](strix_guard.hpp) checks dimensions, weight type, scaling, clipping and route count. Unsupported cases keep the original kernels.

### Independent checks

[Decoding IQ2 and IQ3 signs](signs/) covers four more ways to access the tables. Each GPU result was checked bit for bit against the original Gufo kernel.

| Test | Compared 32-bit outputs | Differences |
|:--|--:|--:|
| [Q8_0](check_q8.hip.cpp) | 164,505,600 | 0 |
| [Q6_K](check_q6.hip.cpp) | 164,505,600 | 0 |
| [Grouped experts](check_moe.hip.cpp) | 513,146,880 | 0 |

An early expert kernel changed some output bits. We rejected that build and kept runtime clipping and scaling in the final implementation. The counts above cover the corrected code on both GPUs. Two extra patterns with missing routes test correctness only.

[Kernel medians](kernels.json) use microseconds. The `fields` array names the columns of each row. Each dense run covers three shapes and six widths with 11 passes of 16 launches. Two seeds rotate eight matrices, a third reuses one. The expert test times eight type and operation combinations, five widths and four patterns over seven passes of six launches. Patterns range from distinct experts to full reuse. These isolated timings guided kernel selection. The answer timings above measure the result.

## Reproduce

Install the [build prerequisites](../../docs/BUILD.md) and follow the [model setup](../../models/deepseek-v41-flash/#run-it) on each host. Start from the repository root and use fresh output directories. Both hosts must use the same overlay.

~~~bash
D=experiments/deepseek-projections
bash "$D/check.sh" --sanitizers
native/build/prepare --out work/ds-kernels gufo-rx4 muse
G=work/ds-kernels/gufo-rx4
bash "$D/apply.sh" "$G"
bash "$D/check.sh" --hip "$G"
SRC_DIR="$PWD/work/ds-kernels" BUILD_DIR="$PWD/build/ds-kernels" bash tools/build.sh gufo-rx4
~~~

Run the HIP checks on an idle gfx1151. Set `ROCM_PATH` if needed. Use `--build-hip` to compile without running. To test only draft width, replace the apply command with `bash experiments/deepseek-pair/apply.sh "$G" adaptive` on clean sources and omit the HIP check and the two kernel flags.

Start rank0 before rank1. For the control, use `--ds-width 0`. Set identical switches on both sides and restart both ranks for each profile.

~~~bash
native/build/pair deepseek-v41-flash "$RANK" --rail "$RAIL" --root "$ROOT" \
  --build "$PWD/build/ds-kernels" --context 1048576 --read-slice 1 \
  --ds-width 2 --ds-dense 0 --ds-experts 0 --run
~~~

On rank0, select one suite per launch. Use `holdout-forward` and `holdout-reverse` for the long set or `short-forward` and `short-reverse` for the short set. Each suite includes one unscored warm-up. Choose a new output file every time.

~~~bash
native/build/bench --model deepseek-v41-flash --family deepseek \
  --suite holdout-forward --out "$ROOT/draft-forward.jsonl"
~~~

Use `--plan` in place of `--out FILE` to inspect the requests. Compare output digests by task before comparing timings. The [C++ reader](../../native/src/projections.cpp) recomputes these tables and the chart. The [tests](../../native/tests/check_projections.cpp) reject missing rows, mismatched outputs and invalid kernel shapes.
