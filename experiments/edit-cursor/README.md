# Predicting repeated edits

**[Русский](README.ru.md) · [Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

<details>
<summary>On this page</summary>

- [How the proposal is found](#how-the-proposal-is-found)
- [Qwen4 35B A3B](#qwen4-35b-a3b)
- [DeepSeek V4.1 Flash](#deepseek-v41-flash)
- [Qwen3.8 Flash Next Q2](#qwen38-flash-next-q2)
- [GLM-5.3 Flash](#glm-53-flash)
- [Muse Glimmer 1.5 30B](#muse-glimmer-15-30b)
- [Qwen3.8 27B](#qwen38-27b)
- [Qwen3.8 Flash Next Q4](#qwen38-flash-next-q4)
- [Six additional editing tasks](#six-additional-editing-tasks)
- [Reproduce the comparison](#reproduce-the-comparison)

</details>

We compare two builds of each model on identical inputs. When the same substitution recurs in a response, the engine proposes future occurrences. The main model verifies each token. The chart shows total response time, including prompt processing and incorrect answers. We measure open generation separately.

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/cursor-time-small-v5878a286dfda.svg">
  <img alt="Time on 12 repeated edits before and after the engine change, with a separate comparison on 63 mixed prompts." src="../../assets/cursor-time-vff35a0799281.svg" width="100%">
</picture>

<!-- cursor-table -->
| Model | 12 edits, s | Change | 10 controls | 63 mixed prompts | All 85 | Passed |
|:--|--:|--:|--:|--:|--:|--:|
| Qwen4 35B A3B | 32.75 → 25.59 | −21.86% | −1.68% | −0.72% | −4.28% | 72/85 |
| DeepSeek V4.1 Flash | 83.99 → 76.83 | −8.52% | +0.43% | −0.87% | −2.27% | 69/85 |
| Qwen3.8 Flash Next Q2 | 53.06 → 42.70 | −19.52% | +0.55% | +0.10% | −3.43% | 65/85 |
| GLM-5.3 Flash | 144.98 → 111.58 | −23.04% | +0.14% | −0.55% | −4.98% | 73/85 |
| Muse Glimmer 1.5 30B | 42.26 → 38.79 | −8.21% | −0.11% | +0.12% | −0.79% | 75/85 |
| Qwen3.8 27B | 117.00 → 106.52 | −8.96% | 0.00% | +0.51% | −1.14% | 65/85 |
| Qwen3.8 Flash Next Q4 | 60.91 → 41.94 | −31.14% | −0.36% | −2.88% | −7.92% | 72/85 |

### How much does one type of edit matter?

Each edit type has two inputs. We count wins on total time for each type and wins on both inputs. We then remove each type in turn and report the range of changes in total time for the ten remaining edits. The last column shows mean time to first token on all twelve inputs.

| Model | Faster in total | Faster on both | Without one type | First token, ms |
|:--|--:|--:|--:|--:|
| Qwen4 35B A3B | 6/6 | 6/6 | −24.80% … −19.24% | 435.4 → 434.8 |
| DeepSeek V4.1 Flash | 5/6 | 4/6 | −9.81% … −7.11% | 696.9 → 683.9 |
| Qwen3.8 Flash Next Q2 | 6/6 | 6/6 | −22.10% … −17.62% | 667.8 → 669.4 |
| GLM-5.3 Flash | 6/6 | 6/6 | −24.07% … −20.79% | 1588.3 → 1593.7 |
| Muse Glimmer 1.5 30B | 6/6 | 6/6 | −8.59% … −7.77% | 1169.6 → 1177.8 |
| Qwen3.8 27B | 5/6 | 5/6 | −10.81% … −7.42% | 1526.0 → 1524.4 |
| Qwen3.8 Flash Next Q4 | 6/6 | 6/6 | −34.91% … −29.11% | 690.7 → 690.6 |
<!-- /cursor-table -->

The first table reports changes in total time. A minus sign means less time. Per model we compare 12 edits, 10 controls and 63 mixed requests in both launch orders. A matched response can still be incorrect. “Passed” counts successful checks on the full set.

## How the proposal is found

The [DeepSeek implementation](../repeated-edits/README.md) starts at a position returned by its copy routine. Other engines can find a position using the [confirmed suffix](cursor.hpp). They search up to 4,096 prompt tokens, compare up to 96 tokens per match and give up after 32 candidate positions. A tie for the longest match cancels the proposal.

Both methods use the [same substitution rules](../repeated-edits/rewrite.hpp). A change must already have appeared in two separate places in this answer. Conflicts prevent reuse. The proposals contain no task-specific instructions. They are discarded after the request.

The [linked edit predictor](paired.hpp) also handles two changes separated by variable text. It aligns up to 512 recent tokens against the input. If a replacement would also affect unchanged phrases, it looks for an earlier edit that preceded this one at least twice and distinguished the copies. It rejects competing explanations and stops before an unfamiliar variant of a recurring edit. The algorithm uses token IDs from this request alone.

For insertions after a variable-length field, a stable boundary to the right can supply the missing context. This requires at least three examples with the same earlier edit, two stable adjacent tokens on the right, and no competing relation or contradictory copy in the observed context.

**Muse** can lose its place when a block ends inside a changed phrase. The [C++ runner](muse.patch) reconstructs the continuation from 8, 12, 16, 24 and 32 tokens back. Each reconstruction must match every token already emitted since that position, including the current anchor. At least two forecasts must supply the same complete next block. Any disagreement among complete replays cancels the forecast. This allows up to 15 draft tokens per GPU verification on one unconstrained greedy request.

**GLM 5.3 Flash** also uses five overlapping forecasts. The [C++ patch](glm.patch) needs two matching continuations and an exact replay of each intervening token. Only the normal greedy path without penalties, forced tokens or a grammar may use them. A reasoning limit stays in force. Its sampler still checks each proposed token and can override the proposal at any step.

**Qwen3.8 27B** uses a [separate limit for repeated edits](dense.patch) on a single request. A trial with up to 31 proposals took 62.75% longer on 12 edits. Above eight rows several specialized kernels were unavailable. The new version needs two matching forecasts and adds 15 proposals to the verified token. It sends contiguous groups of eight rows through the existing projection kernels. It preserves the full reduction dimension and reuses the same eight-row buffer to gather the two vocabulary shards. Copies and neural drafts retain their limits. Projection tiling also applies to other 16-row calls in this profile. The comparison measures these changes together.

In a separate diagnostic run both ranks recorded 183 proposals. One crossed message boundaries and was discarded before verification. For each of the 182 remaining blocks each rank compared all 16 × 248,320 output values after the gather with a full-vocabulary projection of the same hidden states. All 723,107,840 values per rank matched bit for bit. The check covers the output projection. Answer equality is tested separately.

To check the row offsets on a CPU, run `native/build/check_edit_cursor` after the build. Its recording projection checks both input and output strides at 1–64 rows. For a GPU spot check, set `GUFO_MS_TP_VOCAB=check` for both ranks of the Qwen3.8 27B profile. After the first 16-row block, each rank should log `MS_VOCAB` with its rank and `16 3973120 exact`. The shipped check runs once per width. The diagnostic above repeated it on every 16-row block. Restore `GUFO_MS_TP_VOCAB=1` for timings.

**Qwen3.8 Flash Next Q2** adds one more check. On a 42-line file an earlier version dropped one line. That version matched 108 of 109 responses and lost one correct result. We rejected it. Before proposing the next block, the replacement now hides the last 63 committed tokens, predicts them from the earlier context and checks every token. A mismatch leaves the existing decoder in charge. The CPU check reads only this request and runs no extra model pass. The GPU still verifies every new proposal. Matching the test set cannot guarantee equality for all inputs.

On Qwen4 and Flash Next the new proposal is eligible only at temperature zero, without a tool or grammar, a reasoning budget or a log probability request. A repetition penalty can change the winning token. The existing GPU verifier applies the request’s penalties to each successive row using the tentative prefix. At the first disagreement the rest of the proposal is discarded. Other sampling modes keep their previous path.

For DeepSeek, this comparison starts with the [existing edit predictor](../repeated-edits/README.md) enabled on both builds. The [C++ predictor](deepseek/cursor.hpp) tries to align the current suffix first. When a replacement covers the current token, it can move the alignment back by up to six tokens. All intervening tokens must match, including the current one. A matching proposal can be extended. If two forecasts disagree, the new one can take precedence only when the predictor also reconstructs the last 16 steps through the current token and repeats the disputed continuation without seeing them. Every token still goes through the model. The earlier comparison remains in its own report.

## Qwen4 35B A3B

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/cursor-a3b-small-v154bebb35f8f.svg">
  <img alt="Qwen4 35B A3B · time for six types of edits with two prompts per row." src="../../assets/cursor-a3b-v589bbd75194c.svg" width="100%">
</picture>

[C++](a3b.patch) · [85 requests](a3b.json) · [56 engine measurements](results/a3b.json)

<!-- cursor-data-a3b -->
| Group | Passed | Total seconds A → B | Change | AB | BA | Passing only | B faster |
|---|---:|---:|---:|---:|---:|---:|---:|
| Edits | 12/12 | 32.747 → 25.588 | −21.86% | −20.38% | −23.44% | −21.86% | 12/12 |
| Controls | 8/10 | 16.992 → 16.706 | −1.68% | −0.66% | −2.69% | −2.04% | 5/10 |
| Mixed prompts | 52/63 | 149.147 → 148.072 | −0.72% | −0.22% | −1.89% | −0.57% | 32/63 |
| All | 72/85 | 198.886 → 190.366 | −4.28% | −2.88% | −6.92% | −4.41% | 49/85 |

| Edit | Passed | Total seconds A → B | Change |
|---|---:|---:|---:|
| Swift · cases | 2/2 | 3.936 → 3.923 | −0.32% |
| Python · calls | 2/2 | 5.384 → 3.490 | −35.18% |
| TS · routes | 2/2 | 4.615 → 3.305 | −28.40% |
| SQL · table names | 2/2 | 7.012 → 5.172 | −26.24% |
| Russian labels | 2/2 | 6.425 → 5.647 | −12.10% |
| Kotlin · metrics | 2/2 | 5.375 → 4.051 | −24.63% |

Median time per edit 2.61 → 1.96 s. The median paired time change was −25.65%. Removing one edit type at a time gives total time changes from −24.80% to −19.24%. This range describes sensitivity to task selection.
<!-- /cursor-data-a3b -->

## DeepSeek V4.1 Flash

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/cursor-deepseek-small-vecd7001f737c.svg">
  <img alt="DeepSeek V4.1 Flash · time for six types of edits with two prompts per row." src="../../assets/cursor-deepseek-v37599c748c5a.svg" width="100%">
</picture>

[C++](deepseek.patch) · [85 requests](deepseek.json) · [56 engine measurements](results/deepseek.json)

<!-- cursor-data-deepseek -->
| Group | Passed | Total seconds A → B | Change | AB | BA | Passing only | B faster |
|---|---:|---:|---:|---:|---:|---:|---:|
| Edits | 12/12 | 83.991 → 76.835 | −8.52% | −9.01% | −8.03% | −8.52% | 10/12 |
| Controls | 6/10 | 43.287 → 43.472 | +0.43% | +0.56% | +0.29% | +0.52% | 2/10 |
| Mixed prompts | 51/63 | 292.395 → 289.855 | −0.87% | −1.67% | +0.57% | −1.02% | 31/63 |
| All | 69/85 | 419.673 → 410.162 | −2.27% | −2.70% | −1.63% | −2.45% | 43/85 |

| Edit | Passed | Total seconds A → B | Change |
|---|---:|---:|---:|
| Swift · cases | 2/2 | 16.301 → 14.191 | −12.94% |
| Python · calls | 2/2 | 12.786 → 11.836 | −7.43% |
| TS · routes | 2/2 | 10.151 → 10.238 | +0.86% |
| SQL · table names | 2/2 | 18.153 → 15.681 | −13.62% |
| Russian labels | 2/2 | 12.707 → 12.408 | −2.36% |
| Kotlin · metrics | 2/2 | 13.893 → 12.481 | −10.16% |

Median time per edit 6.58 → 6.24 s. The median paired time change was −8.23%. Removing one edit type at a time gives total time changes from −9.81% to −7.11%. This range describes sensitivity to task selection.
<!-- /cursor-data-deepseek -->

## Qwen3.8 Flash Next Q2

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/cursor-flash-q2-small-va2f0db415457.svg">
  <img alt="Qwen3.8 Flash Next Q2 · time for six types of edits with two prompts per row." src="../../assets/cursor-flash-q2-vae30241284ed.svg" width="100%">
</picture>

[C++](flash-q2.patch) · [85 requests](flash-q2.json) · [56 engine measurements](results/flash-q2.json)

<!-- cursor-data-flash-q2 -->
| Group | Passed | Total seconds A → B | Change | AB | BA | Passing only | B faster |
|---|---:|---:|---:|---:|---:|---:|---:|
| Edits | 12/12 | 53.059 → 42.702 | −19.52% | −22.57% | −16.32% | −19.52% | 12/12 |
| Controls | 4/10 | 22.855 → 22.980 | +0.55% | +0.85% | +0.25% | +0.63% | 4/10 |
| Mixed prompts | 49/63 | 215.777 → 215.999 | +0.10% | 0.00% | +0.35% | +0.12% | 27/63 |
| All | 65/85 | 291.690 → 281.681 | −3.43% | −3.17% | −3.92% | −3.83% | 43/85 |

| Edit | Passed | Total seconds A → B | Change |
|---|---:|---:|---:|
| Swift · cases | 2/2 | 6.592 → 6.503 | −1.35% |
| Python · calls | 2/2 | 8.849 → 6.281 | −29.02% |
| TS · routes | 2/2 | 7.592 → 6.265 | −17.48% |
| SQL · table names | 2/2 | 11.351 → 9.146 | −19.42% |
| Russian labels | 2/2 | 10.242 → 7.988 | −22.02% |
| Kotlin · metrics | 2/2 | 8.432 → 6.520 | −22.68% |

Median time per edit 4.27 → 3.27 s. The median paired time change was −18.73%. Removing one edit type at a time gives total time changes from −22.10% to −17.62%. This range describes sensitivity to task selection.
<!-- /cursor-data-flash-q2 -->

## GLM-5.3 Flash

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/cursor-glm-small-va5495ebe136b.svg">
  <img alt="GLM-5.3 Flash · time for six types of edits with two prompts per row." src="../../assets/cursor-glm-vef7b5246e4ac.svg" width="100%">
</picture>

[C++](glm.patch) · [85 requests](glm.json) · [56 engine measurements](results/glm.json)

<!-- cursor-data-glm -->
| Group | Passed | Total seconds A → B | Change | AB | BA | Passing only | B faster |
|---|---:|---:|---:|---:|---:|---:|---:|
| Edits | 11/12 | 144.981 → 111.578 | −23.04% | −23.03% | −23.05% | −23.40% | 12/12 |
| Controls | 8/10 | 66.077 → 66.168 | +0.14% | +0.16% | +0.12% | +0.17% | 3/10 |
| Mixed prompts | 54/63 | 515.545 → 512.696 | −0.55% | −0.37% | −0.93% | −0.60% | 27/63 |
| All | 73/85 | 726.604 → 690.442 | −4.98% | −3.97% | −6.66% | −5.01% | 42/85 |

| Edit | Passed | Total seconds A → B | Change |
|---|---:|---:|---:|
| Swift · cases | 2/2 | 24.717 → 19.607 | −20.67% |
| Python · calls | 2/2 | 23.927 → 15.695 | −34.40% |
| TS · routes | 2/2 | 17.964 → 15.136 | −15.74% |
| SQL · table names | 2/2 | 28.786 → 22.318 | −22.47% |
| Russian labels | 2/2 | 25.042 → 19.987 | −20.18% |
| Kotlin · metrics | 1/2 | 24.546 → 18.834 | −23.27% |

Median time per edit 12.34 → 9.77 s. The median paired time change was −20.83%. Removing one edit type at a time gives total time changes from −24.07% to −20.79%. This range describes sensitivity to task selection.
<!-- /cursor-data-glm -->

## Muse Glimmer 1.5 30B

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/cursor-muse-small-v864c0496150e.svg">
  <img alt="Muse Glimmer 1.5 30B · time for six types of edits with two prompts per row." src="../../assets/cursor-muse-v0c000f75de1d.svg" width="100%">
</picture>

[C++](muse.patch) · [85 requests](muse.json) · [56 engine measurements](results/muse.json)

<!-- cursor-data-muse -->
| Group | Passed | Total seconds A → B | Change | AB | BA | Passing only | B faster |
|---|---:|---:|---:|---:|---:|---:|---:|
| Edits | 12/12 | 42.257 → 38.786 | −8.21% | −8.47% | −7.96% | −8.21% | 12/12 |
| Controls | 8/10 | 43.761 → 43.713 | −0.11% | +0.05% | −0.27% | −0.06% | 6/10 |
| Mixed prompts | 55/63 | 311.444 → 311.826 | +0.12% | +0.58% | −0.79% | +0.13% | 39/63 |
| All | 75/85 | 397.463 → 394.326 | −0.79% | −0.23% | −1.74% | −0.82% | 57/85 |

| Edit | Passed | Total seconds A → B | Change |
|---|---:|---:|---:|
| Swift · cases | 2/2 | 8.013 → 7.203 | −10.12% |
| Python · calls | 2/2 | 6.524 → 5.958 | −8.69% |
| TS · routes | 2/2 | 5.943 → 5.472 | −7.92% |
| SQL · table names | 2/2 | 8.678 → 7.991 | −7.91% |
| Russian labels | 2/2 | 6.564 → 6.031 | −8.12% |
| Kotlin · metrics | 2/2 | 6.535 → 6.132 | −6.17% |

Median time per edit 3.28 → 3.05 s. The median paired time change was −8.23%. Removing one edit type at a time gives total time changes from −8.59% to −7.77%. This range describes sensitivity to task selection.
<!-- /cursor-data-muse -->

## Qwen3.8 27B

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/cursor-dense-small-v1fc298d88345.svg">
  <img alt="Qwen3.8 27B · time for six types of edits with two prompts per row." src="../../assets/cursor-dense-v5b6ff1553844.svg" width="100%">
</picture>

[C++](dense.patch) · [85 requests](dense.json) · [56 engine measurements](results/dense.json)

<!-- cursor-data-dense -->
| Group | Passed | Total seconds A → B | Change | AB | BA | Passing only | B faster |
|---|---:|---:|---:|---:|---:|---:|---:|
| Edits | 12/12 | 117.003 → 106.521 | −8.96% | −9.11% | −8.81% | −8.96% | 11/12 |
| Controls | 4/10 | 54.234 → 54.234 | 0.00% | 0.00% | −0.01% | −0.05% | 4/10 |
| Mixed prompts | 49/63 | 514.526 → 517.175 | +0.51% | +0.71% | +0.07% | +0.48% | 13/63 |
| All | 65/85 | 685.763 → 677.931 | −1.14% | −0.63% | −2.08% | −1.32% | 28/85 |

| Edit | Passed | Total seconds A → B | Change |
|---|---:|---:|---:|
| Swift · cases | 2/2 | 20.007 → 20.011 | +0.02% |
| Python · calls | 2/2 | 17.506 → 15.570 | −11.06% |
| TS · routes | 2/2 | 16.445 → 14.981 | −8.91% |
| SQL · table names | 2/2 | 25.323 → 21.646 | −14.52% |
| Russian labels | 2/2 | 20.312 → 18.409 | −9.37% |
| Kotlin · metrics | 2/2 | 17.410 → 15.904 | −8.65% |

Median time per edit 9.40 → 8.59 s. The median paired time change was −9.26%. Removing one edit type at a time gives total time changes from −10.81% to −7.42%. This range describes sensitivity to task selection.
<!-- /cursor-data-dense -->

## Qwen3.8 Flash Next Q4

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/cursor-flash-q4-small-ve99e64fe7833.svg">
  <img alt="Qwen3.8 Flash Next Q4 · time for six types of edits with two prompts per row." src="../../assets/cursor-flash-q4-v499a728969cb.svg" width="100%">
</picture>

[C++](flash-q4.patch) · [85 requests](flash-q4.json) · [56 engine measurements](results/flash-q4.json)

<!-- cursor-data-flash-q4 -->
| Group | Passed | Total seconds A → B | Change | AB | BA | Passing only | B faster |
|---|---:|---:|---:|---:|---:|---:|---:|
| Edits | 12/12 | 60.909 → 41.944 | −31.14% | −34.32% | −27.72% | −31.14% | 12/12 |
| Controls | 6/10 | 26.310 → 26.216 | −0.36% | −0.96% | +0.25% | −0.31% | 3/10 |
| Mixed prompts | 54/63 | 240.977 → 234.037 | −2.88% | −3.90% | −0.43% | −2.93% | 45/63 |
| All | 72/85 | 328.196 → 302.197 | −7.92% | −8.18% | −7.42% | −8.13% | 60/85 |

| Edit | Passed | Total seconds A → B | Change |
|---|---:|---:|---:|
| Swift · cases | 2/2 | 6.781 → 6.710 | −1.05% |
| Python · calls | 2/2 | 9.701 → 5.884 | −39.35% |
| TS · routes | 2/2 | 8.889 → 5.796 | −34.80% |
| SQL · table names | 2/2 | 13.235 → 8.907 | −32.70% |
| Russian labels | 2/2 | 12.460 → 7.598 | −39.02% |
| Kotlin · metrics | 2/2 | 9.843 → 7.049 | −28.38% |

Median time per edit 4.78 → 3.43 s. The median paired time change was −32.75%. Removing one edit type at a time gives total time changes from −34.91% to −29.11%. This range describes sensitivity to task selection.
<!-- /cursor-data-flash-q4 -->

## Six additional editing tasks

Each input file contains 42 records. The first 12 pairs helped identify a slowdown on paths during development. We measured those inputs again on the final candidate. The next 12 use new values and the same six transformations. The tables include mistakes. These requests are separate from the 85 above.

For Qwen3.8 Flash Next Q2, both sets were already known before the last change. The second includes the missing-line case. Only the third set uses inputs selected after that build. The last column compares the newest 12 pairs for each model.

| Model | Inputs | Exact | Correct | A → B, s | Time change | A first | B first |
|:--|:--|--:|--:|--:|--:|--:|--:|
| [Qwen4 35B A3B](independent/a3b.json) | Retest | 12/12 | 11/12 | 42.36 → 33.32 | -21.33% | -22.86% | -19.83% |
| [Qwen4 35B A3B](independent/a3b.json) | New | 12/12 | 11/12 | 43.58 → 33.60 | -22.90% | -23.40% | -22.42% |
| [DeepSeek V4.1 Flash](independent/deepseek.json) | Retest | 12/12 | 12/12 | 111.40 → 103.08 | -7.47% | -8.17% | -6.81% |
| [DeepSeek V4.1 Flash](independent/deepseek.json) | New | 12/12 | 12/12 | 112.65 → 102.99 | -8.57% | -7.26% | -9.75% |
| [Qwen3.8 Flash Next Q2](independent/flash-q2.json) | Retest | 12/12 | 9/12 | 67.16 → 58.40 | -13.04% | -14.86% | -11.22% |
| [Qwen3.8 Flash Next Q2](independent/flash-q2.json) | Retest 2 | 12/12 | 10/12 | 66.34 → 57.94 | -12.66% | -14.04% | -11.28% |
| [Qwen3.8 Flash Next Q2](independent/flash-q2.json) | New | 12/12 | 9/12 | 67.55 → 57.80 | -14.44% | -15.91% | -12.91% |
| [GLM-5.3 Flash](independent/glm.json) | Retest | 12/12 | 12/12 | 170.33 → 140.71 | -17.39% | -17.05% | -17.73% |
| [GLM-5.3 Flash](independent/glm.json) | New | 12/12 | 12/12 | 169.73 → 136.77 | -19.42% | -20.41% | -18.42% |
| [Muse Glimmer 1.5 30B](independent/muse.json) | Retest | 12/12 | 11/12 | 49.31 → 47.71 | -3.26% | -2.61% | -3.91% |
| [Muse Glimmer 1.5 30B](independent/muse.json) | New | 12/12 | 10/12 | 49.56 → 47.17 | -4.82% | -5.51% | -4.11% |
| [Qwen3.8 27B](independent/dense.json) | Retest | 12/12 | 12/12 | 157.27 → 137.64 | -12.49% | -13.67% | -11.26% |
| [Qwen3.8 27B](independent/dense.json) | New | 12/12 | 12/12 | 155.32 → 139.95 | -9.90% | -7.87% | -11.72% |
| [Qwen3.8 Flash Next Q4](independent/flash-q4.json) | Retest | 12/12 | 9/12 | 76.28 → 57.27 | -24.92% | -25.57% | -24.27% |
| [Qwen3.8 Flash Next Q4](independent/flash-q4.json) | New | 12/12 | 10/12 | 74.92 → 57.52 | -23.23% | -24.93% | -21.53% |

### Results by edit type

| Model | Task | Correct | A → B, s | Time change | New inputs only |
|:--|:--|--:|--:|--:|--:|
| Qwen4 35B A3B | C# | 4/4 | 14.38 → 10.39 | -27.74% | -28.20% |
| Qwen4 35B A3B | Rust | 4/4 | 15.74 → 10.62 | -32.53% | -32.50% |
| Qwen4 35B A3B | Unit labels | 2/4 | 18.07 → 18.33 | +1.43% | +1.19% |
| Qwen4 35B A3B | C++ up to a comment | 4/4 | 11.23 → 8.66 | -22.89% | -24.78% |
| Qwen4 35B A3B | Quoted export | 4/4 | 12.67 → 8.61 | -32.07% | -32.85% |
| Qwen4 35B A3B | nginx paths | 4/4 | 13.84 → 10.31 | -25.50% | -27.07% |
| DeepSeek V4.1 Flash | C# | 4/4 | 43.62 → 36.93 | -15.33% | -17.49% |
| DeepSeek V4.1 Flash | Rust | 4/4 | 32.66 → 32.11 | -1.70% | -2.01% |
| DeepSeek V4.1 Flash | Unit labels | 4/4 | 61.62 → 61.06 | -0.91% | -0.68% |
| DeepSeek V4.1 Flash | C++ up to a comment | 4/4 | 22.64 → 22.51 | -0.58% | -0.37% |
| DeepSeek V4.1 Flash | Quoted export | 4/4 | 25.57 → 24.40 | -4.59% | -8.23% |
| DeepSeek V4.1 Flash | nginx paths | 4/4 | 37.93 → 29.06 | -23.39% | -22.55% |
| Qwen3.8 Flash Next Q2 | C# | 6/6 | 34.20 → 27.26 | -20.29% | -25.90% |
| Qwen3.8 Flash Next Q2 | Rust | 6/6 | 36.53 → 33.89 | -7.22% | -10.44% |
| Qwen3.8 Flash Next Q2 | Unit labels | 0/6 | 43.15 → 42.79 | -0.83% | -0.53% |
| Qwen3.8 Flash Next Q2 | C++ up to a comment | 6/6 | 26.35 → 22.30 | -15.34% | -13.87% |
| Qwen3.8 Flash Next Q2 | Quoted export | 4/6 | 28.78 → 21.84 | -24.11% | -22.74% |
| Qwen3.8 Flash Next Q2 | nginx paths | 6/6 | 32.06 → 26.06 | -18.70% | -18.89% |
| GLM-5.3 Flash | C# | 4/4 | 58.30 → 49.95 | -14.31% | -17.95% |
| GLM-5.3 Flash | Rust | 4/4 | 56.21 → 44.15 | -21.45% | -23.59% |
| GLM-5.3 Flash | Unit labels | 4/4 | 78.24 → 77.41 | -1.07% | -1.16% |
| GLM-5.3 Flash | C++ up to a comment | 4/4 | 45.17 → 34.73 | -23.10% | -23.18% |
| GLM-5.3 Flash | Quoted export | 4/4 | 39.19 → 31.95 | -18.47% | -21.07% |
| GLM-5.3 Flash | nginx paths | 4/4 | 62.94 → 39.28 | -37.60% | -35.97% |
| Muse Glimmer 1.5 30B | C# | 4/4 | 17.02 → 17.12 | +0.62% | -3.06% |
| Muse Glimmer 1.5 30B | Rust | 4/4 | 17.73 → 16.58 | -6.49% | -6.98% |
| Muse Glimmer 1.5 30B | Unit labels | 1/4 | 22.37 → 22.00 | -1.69% | -3.36% |
| Muse Glimmer 1.5 30B | C++ up to a comment | 4/4 | 14.08 → 13.51 | -4.09% | -3.45% |
| Muse Glimmer 1.5 30B | Quoted export | 4/4 | 12.96 → 11.73 | -9.51% | -9.95% |
| Muse Glimmer 1.5 30B | nginx paths | 4/4 | 14.71 → 13.95 | -5.17% | -3.25% |
| Qwen3.8 27B | C# | 4/4 | 50.61 → 45.21 | -10.67% | -11.49% |
| Qwen3.8 27B | Rust | 4/4 | 52.65 → 47.45 | -9.89% | -9.77% |
| Qwen3.8 27B | Unit labels | 4/4 | 68.14 → 63.73 | -6.47% | -4.37% |
| Qwen3.8 27B | C++ up to a comment | 4/4 | 51.78 → 46.30 | -10.59% | -7.36% |
| Qwen3.8 27B | Quoted export | 4/4 | 42.45 → 33.42 | -21.26% | -18.93% |
| Qwen3.8 27B | nginx paths | 4/4 | 46.97 → 41.48 | -11.69% | -10.91% |
| Qwen3.8 Flash Next Q4 | C# | 4/4 | 25.89 → 17.93 | -30.73% | -26.18% |
| Qwen3.8 Flash Next Q4 | Rust | 4/4 | 27.58 → 18.37 | -33.40% | -32.87% |
| Qwen3.8 Flash Next Q4 | Unit labels | 0/4 | 32.75 → 31.66 | -3.31% | -3.66% |
| Qwen3.8 Flash Next Q4 | C++ up to a comment | 4/4 | 19.36 → 14.71 | -24.01% | -24.77% |
| Qwen3.8 Flash Next Q4 | Quoted export | 3/4 | 22.72 → 14.54 | -36.03% | -33.44% |
| Qwen3.8 Flash Next Q4 | nginx paths | 4/4 | 22.89 → 17.57 | -23.24% | -24.91% |

Use the [generator](additional.hpp) with the model, family and port in the instructions below. Start fresh processes for each line. Run the first and third commands on A then B. Run the second and fourth on B then A. Use the last two commands only for the third set. Run the fifth on A then B and the sixth on B then A.

~~~bash
native/build/edit-probe "$PORT" "$model" "$family" 43613 warm held_routing held_rust held_units held_scope held_export held_mounts
native/build/edit-probe "$PORT" "$model" "$family" 70381 warm held_mounts held_export held_scope held_units held_rust held_routing
native/build/edit-probe "$PORT" "$model" "$family" 91349 warm held_routing held_rust held_units held_scope held_export held_mounts
native/build/edit-probe "$PORT" "$model" "$family" 85943 warm held_mounts held_export held_scope held_units held_rust held_routing
native/build/edit-probe "$PORT" "$model" "$family" 26749 warm held_routing held_rust held_units held_scope held_export held_mounts
native/build/edit-probe "$PORT" "$model" "$family" 57419 warm held_mounts held_export held_scope held_units held_rust held_routing
~~~

## Reproduce the comparison

Build the [native tools](../../docs/BUILD.md) and run the offline checks from the repository root. Start in empty source and build directories. Run the build commands on each Linux host. Choose the same profile on both hosts. A stops immediately before the edit-cursor patch and B includes it. Both commands exclude later changes.

~~~bash
cmake --build native/build --target prepare launch draft-probe edit-probe check_edit_cursor check_cursor_examples check_observations pages
native/build/check_edit_cursor
native/build/check_cursor_examples
native/build/check_observations
native/build/edit-probe --check
native/build/edit-probe --check-requests
native/build/pages --check
~~~

For each probe line, start a fresh copy on both hosts. Run A then B for the first and third lines, and B then A for the second and fourth. Set `PORT` to the coordinator port. Exclude the warm-up request on each launch. Each build receives 11 + 11 edit and control requests, then 35 + 28 mixed requests. Only the first 28 from each mixed pass count toward the 56-prompt chart.

<details>
<summary>Reproduce the two builds · Qwen4 35B A3B</summary>

~~~bash
set -eu
profile=qwen4-gufo-pair
for v in A B; do
    export SRC_DIR="$PWD/work/$profile-cursor-$v"
    export BUILD_DIR="$PWD/build/$profile-cursor-$v"
    if [ "$v" = A ]; then
        native/build/prepare --profile "$profile" --before edit-cursor --out "$SRC_DIR"
    else
        native/build/prepare --profile "$profile" --through edit-cursor --out "$SRC_DIR"
    fi
    bash tools/build.sh gufo-rx4
done
~~~

[Launch instructions](../../models/qwen4-35b-a3b/). Use the same weights and options on both hosts. Point both ranks at the matching build directory. The server name below matches the public launch preset. The recorded model name was `qwen4-gufo-pair`. The request digest changes if the name differs.

~~~bash
model=qwen4-35b-a3b
family=qwen
BIN=native/build
"$BIN/edit-probe" "$PORT" "$model" "$family" 3481 warm sync_swift sync_python sync_routes sync_query sync_labels sync_events flagged tools exclude en_sky ts_queue
"$BIN/edit-probe" "$PORT" "$model" "$family" 7883 warm ts_queue en_sky exclude tools flagged sync_events sync_labels sync_query sync_routes sync_python sync_swift
"$BIN/draft-probe" "$PORT" "$model" "$family" 4681 $(cat experiments/block-schedule/broad.txt)
"$BIN/draft-probe" "$PORT" "$model" "$family" 7679 $(cat experiments/verified-drafts/mirror.txt)
~~~

</details>

<details>
<summary>Reproduce the two builds · DeepSeek V4.1 Flash</summary>

~~~bash
set -eu
profile=deepseek41-q2-pair
for v in A B; do
    export SRC_DIR="$PWD/work/$profile-cursor-$v"
    export BUILD_DIR="$PWD/build/$profile-cursor-$v"
    if [ "$v" = A ]; then
        native/build/prepare --profile "$profile" --before edit-cursor --out "$SRC_DIR"
    else
        native/build/prepare --profile "$profile" --through edit-cursor --out "$SRC_DIR"
    fi
    bash tools/build.sh gufo-rx4
done
~~~

[Launch instructions](../../models/deepseek-v41-flash/). Use the same weights and options on both hosts. Point both ranks at the matching build directory. The server name below matches the public launch preset. The recorded model name was `deepseek41-q2-pair`. The request digest changes if the name differs.

~~~bash
model=deepseek-v41-flash
family=deepseek
BIN=native/build
"$BIN/edit-probe" "$PORT" "$model" "$family" 3481 warm sync_swift sync_python sync_routes sync_query sync_labels sync_events flagged tools exclude en_sky ts_queue
"$BIN/edit-probe" "$PORT" "$model" "$family" 7883 warm ts_queue en_sky exclude tools flagged sync_events sync_labels sync_query sync_routes sync_python sync_swift
"$BIN/draft-probe" "$PORT" "$model" "$family" 2659 $(cat experiments/block-schedule/broad.txt)
"$BIN/draft-probe" "$PORT" "$model" "$family" 5827 $(cat experiments/verified-drafts/mirror.txt)
~~~

</details>

<details>
<summary>Reproduce the two builds · Qwen3.8 Flash Next Q2</summary>

~~~bash
set -eu
profile=qwen-fast-pair
for v in A B; do
    export SRC_DIR="$PWD/work/$profile-cursor-$v"
    export BUILD_DIR="$PWD/build/$profile-cursor-$v"
    if [ "$v" = A ]; then
        native/build/prepare --profile "$profile" --before edit-cursor --out "$SRC_DIR"
    else
        native/build/prepare --profile "$profile" --through edit-cursor --out "$SRC_DIR"
    fi
    bash tools/build.sh gufo-rx4
done
~~~

[Launch instructions](../../models/qwen38-flash-next-q2/). Use the same weights and options on both hosts. Point both ranks at the matching build directory. The server name below matches the public launch preset. The recorded model name was `qwen-fast-pair`. The request digest changes if the name differs.

~~~bash
model=qwen38-flash-next-q2
family=qwen
BIN=native/build
"$BIN/edit-probe" "$PORT" "$model" "$family" 3481 warm sync_swift sync_python sync_routes sync_query sync_labels sync_events flagged tools exclude en_sky ts_queue
"$BIN/edit-probe" "$PORT" "$model" "$family" 7883 warm ts_queue en_sky exclude tools flagged sync_events sync_labels sync_query sync_routes sync_python sync_swift
"$BIN/draft-probe" "$PORT" "$model" "$family" 3943 $(cat experiments/block-schedule/broad.txt)
"$BIN/draft-probe" "$PORT" "$model" "$family" 8669 $(cat experiments/verified-drafts/mirror.txt)
~~~

</details>

<details>
<summary>Reproduce the two builds · GLM-5.3 Flash</summary>

~~~bash
set -eu
profile=glm-pair
for v in A B; do
    export SRC_DIR="$PWD/work/$profile-cursor-$v"
    export BUILD_DIR="$PWD/build/$profile-cursor-$v"
    if [ "$v" = A ]; then
        native/build/prepare --profile "$profile" --before edit-cursor --out "$SRC_DIR"
    else
        native/build/prepare --profile "$profile" --through edit-cursor --out "$SRC_DIR"
    fi
    bash tools/build.sh gufo
    bash tools/build.sh laguna
done
~~~

[Launch instructions](../../models/glm53-flash/). Use the same weights and options on both hosts. Point both ranks at the matching build directory. The server name below matches the public launch preset. The recorded model name was `glm-pair`. The request digest changes if the name differs.

~~~bash
model=glm53-flash
family=glm
BIN=native/build
"$BIN/edit-probe" "$PORT" "$model" "$family" 3481 warm sync_swift sync_python sync_routes sync_query sync_labels sync_events flagged tools exclude en_sky ts_queue
"$BIN/edit-probe" "$PORT" "$model" "$family" 7883 warm ts_queue en_sky exclude tools flagged sync_events sync_labels sync_query sync_routes sync_python sync_swift
"$BIN/draft-probe" "$PORT" "$model" "$family" 3767 $(cat experiments/block-schedule/broad.txt)
"$BIN/draft-probe" "$PORT" "$model" "$family" 5947 $(cat experiments/verified-drafts/mirror.txt)
~~~

</details>

<details>
<summary>Reproduce the two builds · Muse Glimmer 1.5 30B</summary>

~~~bash
set -eu
profile=glimmer-pair
for v in A B; do
    export SRC_DIR="$PWD/work/$profile-cursor-$v"
    export BUILD_DIR="$PWD/build/$profile-cursor-$v"
    if [ "$v" = A ]; then
        native/build/prepare --profile "$profile" --before edit-cursor --out "$SRC_DIR"
    else
        native/build/prepare --profile "$profile" --through edit-cursor --out "$SRC_DIR"
    fi
    bash tools/build.sh gufo-rx4
done
~~~

[Launch instructions](../../models/muse-glimmer-15-30b/). Use the same weights and options on both hosts. Point both ranks at the matching build directory. The server name below matches the public launch preset. The recorded model name was `glimmer-pair`. The request digest changes if the name differs.

~~~bash
model=muse-glimmer-15-30b
family=muse
BIN=native/build
"$BIN/edit-probe" "$PORT" "$model" "$family" 3481 warm sync_swift sync_python sync_routes sync_query sync_labels sync_events flagged tools exclude en_sky ts_queue
"$BIN/edit-probe" "$PORT" "$model" "$family" 7883 warm ts_queue en_sky exclude tools flagged sync_events sync_labels sync_query sync_routes sync_python sync_swift
"$BIN/draft-probe" "$PORT" "$model" "$family" 4679 $(cat experiments/block-schedule/broad.txt)
"$BIN/draft-probe" "$PORT" "$model" "$family" 7297 $(cat experiments/verified-drafts/mirror.txt)
~~~

</details>

<details>
<summary>Reproduce the two builds · Qwen3.8 27B</summary>

~~~bash
set -eu
profile=qwen-27b-pair
for v in A B; do
    export SRC_DIR="$PWD/work/$profile-cursor-$v"
    export BUILD_DIR="$PWD/build/$profile-cursor-$v"
    if [ "$v" = A ]; then
        native/build/prepare --profile "$profile" --before edit-cursor --out "$SRC_DIR"
    else
        native/build/prepare --profile "$profile" --through edit-cursor --out "$SRC_DIR"
    fi
    bash tools/build.sh gufo-rx4
done
~~~

[Launch instructions](../../models/qwen38-27b/). Use the same weights and options on both hosts. Point both ranks at the matching build directory. The server name below matches the public launch preset. The recorded model name was `qwen-27b-pair`. The request digest changes if the name differs.

~~~bash
model=qwen38-27b
family=qwen
BIN=native/build
"$BIN/edit-probe" "$PORT" "$model" "$family" 3481 warm sync_swift sync_python sync_routes sync_query sync_labels sync_events flagged tools exclude en_sky ts_queue
"$BIN/edit-probe" "$PORT" "$model" "$family" 7883 warm ts_queue en_sky exclude tools flagged sync_events sync_labels sync_query sync_routes sync_python sync_swift
"$BIN/draft-probe" "$PORT" "$model" "$family" 4241 $(cat experiments/block-schedule/broad.txt)
"$BIN/draft-probe" "$PORT" "$model" "$family" 8863 $(cat experiments/verified-drafts/mirror.txt)
~~~

</details>

<details>
<summary>Reproduce the two builds · Qwen3.8 Flash Next Q4</summary>

~~~bash
set -eu
profile=qwen-quality-pair
for v in A B; do
    export SRC_DIR="$PWD/work/$profile-cursor-$v"
    export BUILD_DIR="$PWD/build/$profile-cursor-$v"
    if [ "$v" = A ]; then
        native/build/prepare --profile "$profile" --before edit-cursor --out "$SRC_DIR"
    else
        native/build/prepare --profile "$profile" --through edit-cursor --out "$SRC_DIR"
    fi
    bash tools/build.sh gufo-rx4
done
~~~

[Launch instructions](../../models/qwen38-flash-next-q4/). Use the same weights and options on both hosts. Point both ranks at the matching build directory. The server name below matches the public launch preset. The recorded model name was `qwen-quality-pair`. The request digest changes if the name differs.

~~~bash
model=qwen38-flash-next-q4
family=qwen
BIN=native/build
"$BIN/edit-probe" "$PORT" "$model" "$family" 3481 warm sync_swift sync_python sync_routes sync_query sync_labels sync_events flagged tools exclude en_sky ts_queue
"$BIN/edit-probe" "$PORT" "$model" "$family" 7883 warm ts_queue en_sky exclude tools flagged sync_events sync_labels sync_query sync_routes sync_python sync_swift
"$BIN/draft-probe" "$PORT" "$model" "$family" 3943 $(cat experiments/block-schedule/broad.txt)
"$BIN/draft-probe" "$PORT" "$model" "$family" 8669 $(cat experiments/verified-drafts/mirror.txt)
~~~

</details>

<!-- cursor-api -->
### API retest

We ran the prior build first, then the deployed build. All outputs matched, including errors. Each timed request produced 320 tokens at temperature zero after warm-up. Total time covers the timed requests only. Four smoke tests and 48 graded tasks ran separately. Fixed order leaves room for timing drift.

| Model | Streams | Median tok/s | First token, ms | Total, s | Smoke | Graded | Prior file |
|:--|--:|--:|--:|--:|--:|--:|:--|
| [DeepSeek V4.1 Flash](../verified-drafts/api/deepseek-v41-flash.json) | 20 | 43.120 → 42.681 | 248.428 → 250.305 | 143.260 → 144.157 | 3/4 | 39/48 | [JSON](previous/deepseek-v41-flash.json) |
| [Qwen3.8 27B](../verified-drafts/api/qwen38-27b.json) | 20 | 33.978 → 33.856 | 322.050 → 322.156 | 187.331 → 187.712 | 3/4 | 35/48 | [JSON](previous/qwen38-27b.json) |
| [Muse Glimmer 1.5 30B](../verified-drafts/api/muse-glimmer-15-30b.json) | 10 | 43.963 → 43.811 | 394.071 → 396.489 | 76.315 → 76.366 | 3/4 | 35/48 | [JSON](previous/muse-glimmer-15-30b.json) |
| [GLM-5.3 Flash](../verified-drafts/api/glm53-flash.json) | 20 | 35.511 → 35.643 | 635.767 → 646.842 | 192.457 → 192.886 | 2/4 | 32/48 | [JSON](previous/glm53-flash.json) |
| [Qwen4 35B A3B](../verified-drafts/api/qwen4-35b-a3b.json) | 20 | 124.252 → 123.835 | 67.258 → 67.259 | 49.688 → 50.145 | 3/4 | 27/48 | [JSON](previous/qwen4-35b-a3b.json) |
| [Qwen3.8 Flash Next Q4](../verified-drafts/api/qwen38-flash-next-q4.json) | 20 | 77.098 → 76.981 | 175.979 → 175.813 | 82.836 → 82.858 | 3/4 | 38/48 | [JSON](previous/qwen38-flash-next-q4.json) |
| [Qwen3.8 Flash Next Q2](../verified-drafts/api/qwen38-flash-next-q2.json) | 20 | 92.782 → 93.044 | 181.090 → 181.403 | 71.974 → 71.257 | 3/4 | 35/48 | [JSON](previous/qwen38-flash-next-q2.json) |
<!-- /cursor-api -->
