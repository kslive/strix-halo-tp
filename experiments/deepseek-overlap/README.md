# DeepSeek V4.1 Flash · transfers between two GPUs

**[Русский](README.ru.md) · [Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

<details>
<summary>On this page</summary>

- [Reading the tables](#reading-the-tables)
- [Draft width](#draft-width)
- [Read during a transfer](#read-during-a-transfer)
- [Stop when the peer is ready](#stop-when-the-peer-is-ready)
- [Split one FFN transfer](#split-one-ffn-transfer)
- [1,024-token answers](#1024-token-answers)
- [Choosing expert kernels](#choosing-expert-kernels)
- [Streaming the output projection](#streaming-the-output-projection)
- [A fourth read-ahead site](#a-fourth-read-ahead-site)
- [Split exchange with read-ahead](#split-exchange-with-read-ahead)
- [Reproduce](#reproduce)

</details>

[Model](../../models/deepseek-v41-flash/) · [Kernel tests](../deepseek-projections/) · [Reproduce](#reproduce)

An **8 MiB** read limit raised pooled decode throughput from **43.09 to 44.76 tok/s** on two Radeon 8060S GPUs. That is **+3.87%** with the same draft policy. It won 20 of 20 comparisons. All 20 response pairs matched.

This test used temperature zero. The [deployment check](../deepseek-pair/) is a separate measurement.

[Sampling and the first token](SAMPLING.md) · [Measurements](requests.json)

![How read-ahead limits change code and prose throughput](../../assets/ds-ahead-v8806a9872883.svg)

## Reading the tables

A pair of Gufo processes on two Radeon 8060S GPUs serves one response at a time. DeepSeek V4.1 Flash 1214 uses resident UD-Q2_K_XL weights with a configured context of 1,048,576 tokens. In the short suite four prompts ask for code and six for prose in English or Russian. The long suite uses 12 different prompts. We excluded warmups and restarted the engine between variants.

Each short-suite response contains 320 tokens at temperature zero with thinking off. The median is taken over individual response rates. Pooled, code and prose rates divide the total number of inter-token gaps by total decode time. Each response contributes 319 gaps from first token to last. These rates exclude loading and time to first token. Changes and wins compare each run with mode 0 of the same build and prompt order.

The [timing records](streams.json) include input lengths, timestamps and SHA-256 digests of the responses to [public tasks](../../bench/prompts.json). Each response must match its control. Repeating the same tasks helps measure timing variation and leaves the number of distinct tasks unchanged.

## Draft width

We first tested the [width selector](../deepseek-pair/strix_width.hpp) without additional decoder changes. Mode 0 keeps Gufo’s width selection. Mode 2 weighs the estimated probability of accepting another proposed token against its verification cost. Each run uses ten tasks in forward and reverse order. The second run swaps the order of the two modes.

<!-- trial-adaptive -->
| Mode | n | Median | Pooled | Code | Prose | Change | Wins |
|:--|--:|--:|--:|--:|--:|--:|--:|
| 0 | 40 | 38.80 | **41.46** | 58.52 | 34.72 | — | — |
| 2 | 40 | 40.36 | **43.10** | 58.08 | 36.78 | +3.95% | 26/40 |
<!-- /trial-adaptive -->

The following comparisons keep width mode 2 on for the control and each variant. Changes across tables are not additive.

## Read during a transfer

An output matrix on each GPU needs rows from both stations. The `ahead` patch starts the gather, submits read-only loads of weights needed by the next operation, then finishes the original gather. The loads use Gufo’s existing Qwen4 prefetch kernel. They do not update a weight, change an activation or change the wire format. Each read is limited by the actual tensor size. A larger limit does not promise that every byte stays in cache.

<!-- trial-ahead -->
| Mode | n | Median | Pooled | Code | Prose | Change | Wins |
|:--|--:|--:|--:|--:|--:|--:|--:|
| 0 | 20 | 40.11 | **43.09** | 58.16 | 36.75 | — | — |
| 1 | 20 | 40.96 | **43.48** | 58.96 | 37.00 | +0.90% | 13/20 |
| 2 | 20 | 40.91 | **44.09** | 59.62 | 37.57 | +2.31% | 18/20 |
| 3 | 20 | 42.00 | **44.60** | 60.13 | 38.05 | +3.49% | 19/20 |
| 4 | 20 | 41.76 | **44.76** | 60.48 | 38.15 | +3.87% | 20/20 |
| 5 | 20 | 40.34 | **43.58** | 58.63 | 37.21 | +1.12% | 17/20 |
| 6 | 20 | 40.59 | **43.62** | 58.99 | 37.17 | +1.23% | 16/20 |
| 7 | 20 | 40.04 | **43.16** | 58.31 | 36.80 | +0.17% | 12/20 |
<!-- /trial-ahead -->

* Modes 1–4 read up to 2, 4, 6 or 8 MiB per exchange with 80 workgroups. The three sites are the attention output projection, the shared expert and the next layer’s attention weights.
* Modes 5–7 isolate these sites in that order, each with a 4 MiB limit. Modes 8 and 9 are implemented for the same limit with 32 and 160 workgroups. The first sweep did not measure them.

The [larger limits](large/) use the same decoder and a different policy header. A mode number refers to its own build.

<!-- trial-large -->
| Mode | n | Median | Pooled | Code | Prose | Change | Wins |
|:--|--:|--:|--:|--:|--:|--:|--:|
| 0 | 10 | 39.95 | **43.31** | 58.42 | 36.94 | — | — |
| 1 | 10 | 41.96 | **44.87** | 60.44 | 38.29 | +3.61% | 10/10 |
| 2 | 10 | 41.80 | **44.46** | 61.08 | 37.64 | +2.66% | 8/10 |
| 3 | 10 | 42.20 | **44.92** | 60.80 | 38.26 | +3.72% | 10/10 |
| 4 | 10 | 41.49 | **44.61** | 60.80 | 37.89 | +3.01% | 10/10 |
| 5 | 10 | 41.04 | **43.97** | 60.40 | 37.22 | +1.52% | 8/10 |
| 6 | 10 | 41.98 | **44.56** | 60.43 | 37.92 | +2.89% | 9/10 |
| 7 | 10 | 41.67 | **45.01** | 60.40 | 38.48 | +3.93% | 10/10 |
| 8 | 10 | 41.38 | **44.59** | 60.64 | 37.90 | +2.96% | 10/10 |
| 9 | 10 | 41.34 | **44.43** | 60.04 | 37.87 | +2.59% | 10/10 |
<!-- /trial-large -->

| Mode | Limit | Workgroups |
|:--|:--|--:|
| 1–5 | 8, 10, 12, 16, 20 MiB | 80 |
| 6, 7 | 8 MiB | 40, 160 |
| 8, 9 | 12 MiB | 40, 160 |

## Stop when the peer is ready

The [HIP kernel](strix_overlap.hip.cpp) reads one word per 64-byte line by default. It checks the incoming completion counter between batches. The existing receiver still performs the wait and its error checks. The read limit scales with the number of rows for the output and routed layers. It stays at 1 MiB for the other two sites.

Mode 5 raised throughput from **43.11 to 44.42 tok/s**. All ten pairs improved. Mode 2 reads the same weights and checks the peer signal between batches. Throughput fell to **40.15 tok/s**. All ten pairs lost to mode 5.

<!-- trial-overlap -->
| Mode | n | Median | Pooled | Code | Prose | Change | Wins |
|:--|--:|--:|--:|--:|--:|--:|--:|
| 0 | 10 | 40.18 | **43.11** | 58.33 | 36.73 | — | — |
| 1 | 10 | 36.43 | **39.44** | 54.30 | 33.36 | -8.51% | 0/10 |
| 2 | 10 | 37.35 | **40.15** | 55.06 | 34.01 | -6.88% | 0/10 |
| 3 | 10 | 38.93 | **41.25** | 56.64 | 34.93 | -4.31% | 0/10 |
| 4 | 10 | 38.78 | **41.54** | 56.66 | 35.27 | -3.64% | 0/10 |
| 5 | 10 | 41.18 | **44.42** | 60.41 | 37.76 | +3.03% | 10/10 |
| 6 | 10 | 36.65 | **39.80** | 54.39 | 33.76 | -7.69% | 0/10 |
| 7 | 10 | 39.11 | **42.15** | 57.20 | 35.87 | -2.23% | 2/10 |
| 8 | 10 | 38.60 | **41.81** | 56.94 | 35.51 | -3.03% | 1/10 |
| 9 | 10 | 37.54 | **40.14** | 55.38 | 33.92 | -6.89% | 0/10 |
<!-- /trial-overlap -->

| Mode | Sites | Detail |
|:--|:--|:--|
| 1 | All four | Read the selected experts as well |
| 2 | Attention output and FFN | Include selected experts |
| 3 | FFN only | Include selected experts |
| 4 | Attention output only | Fixed weights |
| 5 | Same as 2 | Finish the full read even when the transfer has completed |
| 6 | Same as 2 plus the next layer | Include selected experts |
| 7 | Shared expert and next layer | Fixed weights |
| 8 | Same as 2 | 128-byte stride |
| 9 | Same as 2 | Skip the routed expert weights |

On each GPU the [independent checks](check_overlap.hip.cpp) covered 10,420,260 addresses and 216 Q8 matrix-vector operations. All 1,935,360 output words matched. This isolates address selection and arithmetic. End-to-end response checks appear in the table above.

## Split one FFN transfer

The [split patch](split.patch) separates the shared and routed feed-forward exchanges. Both stations must opt in for a block. They use a spare slot in the existing five-token draft message. A full block, a sampled block, conflicting settings or an unsupported shape uses the original schedule.

Mode 2 led the first pass on pooled throughput at **44.15 tok/s**, up from **43.18**. It won 9 of 10 pairs. Further down we repeat this experiment with read-ahead at three other sites.

<!-- trial-split -->
| Mode | n | Median | Pooled | Code | Prose | Change | Wins |
|:--|--:|--:|--:|--:|--:|--:|--:|
| 0 | 10 | 40.42 | **43.18** | 57.79 | 36.95 | — | — |
| 1 | 10 | 41.10 | **43.88** | 58.70 | 37.55 | +1.61% | 10/10 |
| 2 | 10 | 41.48 | **44.15** | 58.54 | 37.93 | +2.24% | 9/10 |
| 3 | 10 | 41.11 | **43.97** | 58.53 | 37.71 | +1.82% | 8/10 |
| 4 | 10 | 40.28 | **43.66** | 58.97 | 37.22 | +1.11% | 8/10 |
<!-- /trial-split -->

Mode 1 starts the routed exchange before finishing the shared exchange. Mode 2 finishes the shared exchange first. Both can run the shared down projection while the routed rows are in transit. Modes 3 and 4 restrict mode 1 to two or three rows and four or five rows respectively.

## 1,024-token answers

Each comparison ran the same 12 [tasks](../deepseek-projections/holdout.json) twice. The second pass reversed the task and launch orders. The [timing file](long.json) contains 144 answers after warmup. We checked the prompt token count and output digest of each answer against the original holdout. The context limit was 1,048,576 tokens, with temperature zero and thinking off.

**Read-ahead and draft width together.** The `ahead` build ran with `--ds-width 0 --ds-ahead 0` and `--ds-width 2 --ds-ahead 4`. Both settings change here, so the table measures their combined effect.

<!-- prefetch-long -->
| Tasks | Control | Variant | Change | Faster | At least 50¹ |
|:--|--:|--:|--:|--:|--:|
| All prompts | 45.39 | **47.29** | +4.21% | 23/24 | 12 → 12 |
| Code | 61.40 | **63.27** | +3.05% | 11/12 | 12 → 12 |
| Prose | 36.00 | **37.76** | +4.90% | 12/12 | 0 → 0 |

Faster in both orders on **11 of 12** tasks. The 95% prompt bootstrap interval for the pooled change is **3.04% … 5.45%**.
<!-- /prefetch-long -->

**Expert projections.** In the [projection build](../deepseek-projections/), both runs used `--ds-width 2 --ds-dense 0`. The experiment changed `--ds-experts 0` to `--ds-experts 1` with read-ahead off.

We verified the binaries and selected profiles on both systems. Only rank 0 reported kernel call counts. The rank 1 worker exits through `std::_Exit`, bypassing the counter printout during decoder teardown. The table measures a single response generated by the pair.

<!-- experts-long -->
| Tasks | Control | Variant | Change | Faster | At least 50¹ |
|:--|--:|--:|--:|--:|--:|
| All prompts | 45.76 | **45.99** | +0.51% | 17/24 | 12 → 12 |
| Code | 61.67 | **62.11** | +0.71% | 10/12 | 12 → 12 |
| Prose | 36.37 | **36.51** | +0.40% | 7/12 | 0 → 0 |

Faster in both orders on **6 of 12** tasks. The 95% prompt bootstrap interval for the pooled change is **0.11% … 0.93%**.
<!-- /experts-long -->

**Additional check.** The [separate build](combined/) uses `--ds-width 2 --ds-ahead 4` in both runs. We compare mode 0 with `--ds-split-ahead 2`.

<!-- extension-long -->
| Tasks | Control | Variant | Change | Faster | At least 50¹ |
|:--|--:|--:|--:|--:|--:|
| All prompts | 47.23 | **47.86** | +1.34% | 15/24 | 12 → 12 |
| Code | 63.45 | **63.20** | -0.40% | 3/12 | 12 → 12 |
| Prose | 37.62 | **38.52** | +2.39% | 12/12 | 0 → 0 |

Faster in both orders on **6 of 12** tasks. The 95% prompt bootstrap interval for the pooled change is **0.34% … 2.10%**.
<!-- /extension-long -->

**Why the median is 50.00 tok/s.** In mode 2, the fastest prose response ran at 40.98 tok/s and the slowest code response at 59.02. The median of 24 rates falls halfway between them. Dividing all token intervals by total decode time gives **47.86 tok/s**. All 12 code responses exceeded 50 tok/s. Every prose response fell below that threshold.

¹ Throughput in tok/s divides the total number of inter-token intervals by their combined time. “Faster” counts wins in paired requests. The last column counts individual answers reaching 50 tok/s in each mode. The comparisons use different controls, so their gains cannot be added. We drew 50,000 bootstrap samples of the 12 prompts with replacement. Each draw keeps both orders of a prompt together.

## Choosing expert kernels

The control and variants here all use `--ds-width 2 --ds-ahead 4`. This measures weight decoding after read-ahead tuning. Mode 0 retains the original kernels. Mode 1 changes IQ2_XXS down only. Mode 2 enables the selected IQ3_XXS kernels. Mode 3 enables both changes.

<!-- trial-books -->
| Mode | n | Median | Pooled | Code | Prose | Change | Wins |
|:--|--:|--:|--:|--:|--:|--:|--:|
| 0 | 20 | 41.49 | **44.86** | 60.58 | 38.24 | — | — |
| 1 | 20 | 42.16 | **44.95** | 60.40 | 38.40 | +0.21% | 10/20 |
| 2 | 20 | 41.78 | **44.99** | 60.69 | 38.38 | +0.31% | 11/20 |
| 3 | 20 | 41.78 | **44.91** | 60.34 | 38.37 | +0.12% | 10/20 |
<!-- /trial-books -->

Across both orders the IQ3-only path gave the highest pooled rate, **+0.31%**. It won 11 of 20 pairs and only 3 of 10 tasks in both orders. With 20,000 paired resamples of the ten tasks, the 95% interval spans −0.56% to +1.13%. All 80 answers matched. The default keeps the stock kernels.

[IQ2 and IQ3 tables](../deepseek-projections/signs/dispatch/)

## Streaming the output projection

Mode 0 gathers every token score in one exchange. Modes 1–3 start sending after roughly 50%, 67% or 75% of each rank’s rows are ready. Mode 4 uses three pieces. Every run uses `--ds-width 2 --ds-ahead 4` and the first-token agreement check.

<!-- trial-vocab -->
| Mode | n | Median | Pooled | Code | Prose | Change | Wins |
|:--|--:|--:|--:|--:|--:|--:|--:|
| 0 | 20 | 41.36 | **44.67** | 60.39 | 38.06 | — | — |
| 1 | 20 | 41.83 | **44.81** | 59.77 | 38.40 | +0.32% | 11/20 |
| 2 | 20 | 41.69 | **44.73** | 60.45 | 38.12 | +0.13% | 12/20 |
| 3 | 20 | 41.53 | **44.35** | 60.12 | 37.74 | -0.73% | 7/20 |
| 4 | 20 | 41.57 | **44.44** | 60.60 | 37.73 | -0.52% | 9/20 |
<!-- /trial-vocab -->

[Patch, settings and GPU checks](vocab/)

## A fourth read-ahead site

All three 8 MiB limits stay in place. Mode 0 keeps the combined FFN exchange unchanged. Modes 1, 2 and 3 read up to 2, 4 and 8 MiB of shared down weights with 80 workgroups. Modes 4 and 5 keep the 8 MiB cap and use 40 or 160 groups.

<!-- trial-mid -->
| Mode | n | Median | Pooled | Code | Prose | Change | Wins |
|:--|--:|--:|--:|--:|--:|--:|--:|
| 0 | 20 | 41.87 | **44.94** | 60.51 | 38.36 | — | — |
| 1 | 20 | 42.14 | **45.15** | 60.90 | 38.50 | +0.45% | 14/20 |
| 2 | 20 | 42.29 | **45.53** | 60.78 | 39.01 | +1.31% | 15/20 |
| 3 | 20 | 42.47 | **45.48** | 60.78 | 38.94 | +1.19% | 16/20 |
| 4 | 20 | 42.38 | **45.49** | 60.82 | 38.94 | +1.21% | 15/20 |
| 5 | 20 | 42.45 | **45.38** | 61.04 | 38.75 | +0.97% | 16/20 |

<details>
<summary>How often did the gain survive reversing the order?</summary>

| Mode | Won both passes | 95% interval | p | Holm p |
|:--|--:|--:|--:|--:|
| 1 | 5/10 | -0.16% … 1.02% | 0.1777 | 0.3164 |
| 2 | 6/10 | 0.55% … 2.10% | 0.0156 | 0.1094 |
| 3 | 7/10 | 0.55% … 1.76% | 0.0195 | 0.1172 |
| 4 | 5/10 | 0.36% … 2.00% | 0.0312 | 0.1562 |
| 5 | 7/10 | 0.20% … 1.75% | 0.0430 | 0.1719 |

Each of ten prompts contributes both runs. The interval describes variation across prompts in the pooled rate change (50,000 bootstrap samples per mode). The two-sided sign-flip test flips the paired time differences in all 1,024 ways. Holm adjustment covers all nine modes tested on top of 8 MiB across both experiments. These checks assume exchangeable timing differences under the null. Shared startup and thermal drift can affect a whole run.

</details>
<!-- /trial-mid -->

[Patch, settings and bounds checks](mid/)

## Split exchange with read-ahead

We repeat the comparison with 8 MiB read-ahead at three sites. Mode 0 sends both FFN branches together. Mode 1 splits all eligible blocks and mode 2 finishes the shared transfer first. Modes 3 and 4 apply mode 1 only to blocks with two or three rows and four or five rows, respectively. The second pass reverses both tasks and settings.

<!-- trial-combined -->
| Mode | n | Median | Pooled | Code | Prose | Change | Wins |
|:--|--:|--:|--:|--:|--:|--:|--:|
| 0 | 20 | 41.88 | **44.93** | 60.60 | 38.32 | — | — |
| 1 | 20 | 42.88 | **45.59** | 60.88 | 39.05 | +1.47% | 15/20 |
| 2 | 20 | 42.53 | **45.83** | 61.02 | 39.31 | +2.01% | 18/20 |
| 3 | 20 | 42.63 | **45.62** | 60.90 | 39.08 | +1.53% | 18/20 |
| 4 | 20 | 41.92 | **45.20** | 60.95 | 38.56 | +0.60% | 13/20 |

<details>
<summary>How often did the gain survive reversing the order?</summary>

| Mode | Won both passes | 95% interval | p | Holm p |
|:--|--:|--:|--:|--:|
| 1 | 6/10 | 0.41% … 2.49% | 0.0430 | 0.1719 |
| 2 | 8/10 | 1.30% … 2.53% | 0.0078 | 0.0625 |
| 3 | 8/10 | 0.78% … 2.26% | 0.0039 | 0.0352 |
| 4 | 4/10 | -0.16% … 1.25% | 0.1582 | 0.3164 |

Each of ten prompts contributes both runs. The interval describes variation across prompts in the pooled rate change (50,000 bootstrap samples per mode). The two-sided sign-flip test flips the paired time differences in all 1,024 ways. Holm adjustment covers all nine modes tested on top of 8 MiB across both experiments. These checks assume exchangeable timing differences under the null. Shared startup and thermal drift can affect a whole run.

</details>
<!-- /trial-combined -->

[Patches and two-rank checks](combined/)

## Reproduce

On both hosts, set up the [build environment](../../docs/BUILD.md) and [model files](../../models/deepseek-v41-flash/#run-it). Start at the repository root. Give each variant a fresh directory. This example uses `ahead`.

~~~bash
D=experiments/deepseek-overlap
V=ahead
bash "$D/check.sh" --sanitizers
native/build/prepare --out "work/ds-$V" gufo-rx4 muse
G="work/ds-$V/gufo-rx4"
bash "$D/apply.sh" "$G" "$V"
SRC_DIR="$PWD/work/ds-$V" BUILD_DIR="$PWD/build/ds-$V" bash tools/build.sh gufo-rx4
~~~

The `ahead` and `large` builds share an option and use different size tables. The `overlap` build adds a test on an idle gfx1151. After applying that patch, run `bash "$D/check.sh" --hip "$G"` on each host. Use `--build-hip` to compile the test without running it. For the width-only comparison, apply the [adaptive variant](../deepseek-pair/) to clean sources and use only `--ds-width 0` or `--ds-width 2`.

Start rank0 before rank1. Match the build and settings on both hosts. Restart both processes between modes. Set exactly one of `--ds-ahead`, `--ds-overlap`, `--ds-split` or `--ds-draw`. Mode 0 disables the corresponding experiment.

~~~bash
native/build/pair deepseek-v41-flash "$RANK" --rail "$RAIL" --root "$ROOT" \
  --build "$PWD/build/ds-$V" --context 1048576 --read-slice 1 \
  --ds-width 2 --ds-ahead 4 --run
~~~

Run one suite per launch on rank0. Always use a new output file. Use `short-forward` or `short-reverse` for one pass, `speed` for both passes after a single warmup, and `holdout-forward` or `holdout-reverse` for longer responses.

~~~bash
native/build/bench --model deepseek-v41-flash --family deepseek \
  --suite short-forward --out "$ROOT/ds-$V-forward.jsonl"
~~~

Replace `--out FILE` with `--plan` to inspect requests offline. Add `--temperature server` to omit the temperature field. Add `--seed 104729` for the fixed-seed comparison. The explicit control uses `--temperature 1 --seed 104729`. Sampling options work with DeepSeek short and holdout trials, plus `smoke` and `quality`. The `speed` suite keeps temperature zero.
