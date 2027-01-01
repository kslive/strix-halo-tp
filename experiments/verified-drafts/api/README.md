# Current two-station API retest

**[Home](../../../README.md) · [Experiments](../../../LAB.md) · [Results](../../../RESULTS.md) · [C++ & HIP](../../../PATCHES.md)**

The [main chart](../../../README.md#models) uses the median of the per-answer rates in these snapshots. The single-host reference is unchanged. For the controlled benchmark of code, tools and prose, see the [full engine comparison](../../engine-pairs/). Timings across different measurement dates can drift. Use the matched controls for estimates of the patch effect.

**Which build to use.** To reproduce the main chart, use the [standard patch order](../../../PATCHES.md#patch-order-by-model) without the optional `--branch-cache 1` or `--defer-short-forks` switches. The [separate dialogue comparison](../../dialogue/README.md#return-to-a-branch-with-1-gib) measures those changes on DeepSeek and Muse.

## Measurement

Run the installed engine on an isolated loopback port with the same weights, two-station split, prompt template, context size and read-ahead profile. Use one client at a time. Start a fresh engine for each model, warm it up once, then run the speed, smoke and quality suites in order. The API stream excludes OMP startup, routing and the client network. Cache hits remain in the data.

### Repeat the chart test

Use the port and alias of the running two-host service. Each command targets a different model. Start only the service you intend to test. These examples use port 8080.

```bash
native/build/bench --model glm-pair --family glm --port 8080 --suite api --out glm-api.jsonl
native/build/bench --model deepseek41-q2-pair --family deepseek --port 8080 --suite api --out deepseek-api.jsonl
```

[The C++ client](../../../native/cli/bench.cpp) makes one warm-up request, then runs the speed, smoke and quality suites in a single process. It saves unrounded stream timestamps and response digests and refuses to overwrite an existing file. Replace `--out FILE` with `--plan` to print the requests offline. The [suite tests](../../../native/tests/check_bench.cpp) compare every request with the corresponding individual suite. The median excludes the first token of each answer from its decode interval.

Each speed request uses temperature zero, reasoning off and a 320-token output. The ten prompts also run in reverse order except on Muse, which uses only the reverse pass. Decode speed is 319 divided by the time between the first and last token events. The four smoke checks and 48 quality checks include failures. The acceptance check compares the output hash, length, finish reason, reasoning length and verdict to the previous [read-ahead snapshot](../../read-ahead/runs.json) or to a complete, paired control in the same environment. It does not imply correctness on untested prompts.

### Qwen3.8 Flash Next Q2

The [72 loader pairs](../../edit-cursor/previous/qwen38-flash-next-q2.json) compare [local and shared reads](../../paired-rows/#api-retest) with the same verified draft code. The loader comparison ran the control first. The [earlier measurements](../../paired-rows/previous/qwen38-flash-next-q2.json) are preserved.

### Muse

The [prior 10-answer API median](../../edit-cursor/previous/muse-glimmer-15-30b.json) was **40.93 tok/s**. The earlier published value was 43.25 tok/s. All ten text hashes differ from that archive, so this is a change across runs, with no causal attribution. We reran the original binary on the current system with the same requests. It measured **41.14 tok/s**. All **62/62** response and reasoning hashes match between the two fresh builds. Both passed 3/4 smoke checks and 36/48 quality checks. There was no speed gain on this small text suite. The tool-call gain on the [mixed benchmark](../) is workload-specific.

For profiles listed in [the cursor retest](../../edit-cursor/#api-retest), the current control uses the immediately preceding build. The individual experiments below keep their own controls and timings.

The optional `control` object records all three series from the paired baseline. For DeepSeek the control uses [overlapping transfers](../../block-schedule/) and [shared reads](../../paired-load/). The [prior retest](../../field-transfer/previous/deepseek-v41-flash.json) isolates loading. Both sides now use [field prediction](../../field-transfer/) from the [previous 72 pairs](../../repeated-edits/previous/deepseek-v41-flash.json). The preceding comparison adds [repeated edit prediction](../../repeated-edits/). For GLM-5.3 Flash the control includes [prompt partitioning](../../prompt-partition/) and [striped reads](../../striped-load/). For Qwen3.8 Flash Next Q2 the control loads expert rows locally. The [Qwen4 sampling retests](../../sampled-rows/#api-retest) use temperature zero, which bypasses sampled drafts. The [additional Qwen reader comparisons](../../paired-rows/mixed.md#api-retest) use the deployed generation code on both sides. For [Qwen loader retests](../../fast-start/#api-after-switching-the-loader) it is the full-block reader with the same draft settings. Remaining controls use the pre-patch engine. A fresh comparison requires identical requests, cache counts, response hashes, reasoning hashes, lengths, finish reasons and grades.

### GLM-5.3 Flash

We recorded [72 requests](../../edit-cursor/previous/glm53-flash.json) after enabling [verified field predictions](../../field-transfer/). We ran the previous profile first and the new build second. Timing begins after startup. Both produced identical outputs, reasoning, tool calls, grades and finish status, including failures. The 20 speed prompts request 320 tokens each. The transformation study uses separate prompts.

| Prediction | Median tok/s | First token, ms | Sum to token 320, s | Smoke | Graded |
| :-- | --: | --: | --: | --: | --: |
| Previous profile | 35.679 | 646.5 | 192.691 | 2/4 | 32/48 |
| Field prediction | 35.645 | 640.7 | 193.169 | 2/4 | 32/48 |

#### Earlier loader test

We compared the two loaders on [72 requests](../../field-transfer/previous/glm53-flash.json) after enabling [striped reads](../../striped-load/). We ran the two builds in sequence, local reads first. The timer for each request starts after the model is ready. Both builds returned the same output, reasoning, finish status and grade on all 72 requests, including errors.

| Read path | Median tok/s | First token, ms | Sum to token 320, s | Smoke | Graded |
| :-- | --: | --: | --: | --: | --: |
| Local reads | 35.601 | 640.0 | 193.140 | 2/4 | 32/48 |
| Striped reads | 35.604 | 652.3 | 193.347 | 2/4 | 32/48 |

#### Earlier prompt partition test

After deploying the new [prompt partition](../../prompt-partition/), we ran [72 requests](../../striped-load/previous/glm53-flash.json) on each build in sequence, starting with the previous build. This measures the API on short prompts. For long prompts, see the direct [prefill measurements](../../prompt-partition/results/glm.json). The [earlier measurements](../../prompt-partition/previous/glm53-flash.json) are preserved.

| GLM-5.3 Flash | Median tok/s | First token, ms | Sum to token 320, s | Smoke | Graded |
| :-- | --: | --: | --: | --: | --: |
| Before | 35.649 | 639.1 | 192.826 | 2/4 | 32/48 |
| After | 35.632 | 631.2 | 192.861 | 2/4 | 32/48 |

All 72 output digests match. The total is the sum of 20 independent request times to the final token. The short API test shows no meaningful gain in decode speed. The patch changes long prompt processing.

### DeepSeek V4.1 Flash

We measured the [two builds](../../edit-cursor/previous/deepseek-v41-flash.json) after enabling [repeated edit prediction](../../repeated-edits/). The control using [field prediction](../../field-transfer/) ran first. All 72 pairs matched, including failed checks. Startup is measured separately. The [previous A and B pair](../../paired-load/previous/deepseek-v41-flash.json) and both of its launch orders stay available.

The [new transfer order](../../block-schedule/span.patch) was retested on the pair after deployment. A fresh copy of the previous C++ build ran first. The [first-round API pair](../../block-schedule/previous/deepseek-v41-flash.json) remains available separately.

The two-host run uses the 1M DSpark profile. The [earlier run](../../../models/deepseek-v41-flash/deployed.json) remains available. The [latest snapshot](deepseek-v41-flash.json) includes a contemporary control on all 72 requests. Speed, smoke checks and quality checks have separate rows. Every case must preserve the response, reasoning hash, token counts, cache use, finish reason and grade. The client calls the same alias on both builds. The measurements cover time after loading.

An earlier run of the patched build stopped after 57 of the 72 requests. It overlapped with compilation on the test hardware. The cause of the stop is unresolved. Its 20 speed samples had a median of 41.96 tok/s. That first comparison was repeated from the start. In each round both complete runs used the same request order, with no concurrent compilation. The chart uses B from the second comparison. See the [mixed workloads](../README.md) for a separate test of structured output and tool calls.

<!-- schedule-api -->
| Build pair | API, tok/s | Change | First token, ms | Smoke | Checks |
|---|---:|---:|---:|---:|---:|
| Original → A | 43.15 → 43.20 | +0.13% | 244.4 → 245.1 | 3/4 | 39/48 |
| A → B | 43.18 → 42.84 | -0.78% | 250.2 → 244.4 | 3/4 | 39/48 |
| B → shared reads | 42.85 → 42.82 | -0.07% | 245.3 → 247.3 | 3/4 | 39/48 |
| Shared reads → field prediction | 43.20 → 42.92 | -0.64% | 246.2 → 247.0 | 3/4 | 39/48 |
| Field prediction → edits | 43.12 → 42.68 | -1.02% | 248.4 → 250.3 | 3/4 | 39/48 |
<!-- /schedule-api -->

### Checking both launch orders

In [the second round](../../block-schedule/previous/deepseek-reverse.json) B started first. All 72 requests matched across all four runs. Each cell below shows A → B regardless of run order. The AB values here come from the original 20-answer transfer test. The last row uses all 40 replies per build. Each sum includes first-token latency and ends at the last token. The pooled rate uses 319 intervals per reply and excludes first-token latency.

<!-- api-orders -->
| Run order | Responses per build | Median API, tok/s | Sum to token 320, s |
|---|---:|---:|---:|
| AB | 20 | 43.18 → 42.84 | 144.82 → 143.23 |
| BA | 20 | 42.82 → 43.06 | 143.74 → 143.01 |
| Both | 40 | 42.84 → 42.97 | 288.55 → 286.24 |

Pooled decode rate change 0.76% [0.02% … 1.70%]. Time saved 0.80% [0.08% … 1.70%].
<!-- /api-orders -->

The 95% intervals use 10,000 resamples of the ten distinct prompts. All repeats of a prompt stay together. This describes this set of prompts and two launch orders. It cannot establish the effect on every workload.

## Replay

From the repository root, build the [native tools](../../../docs/BUILD.md). Replace the port and use the exact model alias in its snapshot. The family is `qwen`, `glm`, `deepseek` or `muse`. The set number identifies a run and does not change these fixed prompts.

```sh
dir=experiments/verified-drafts/api
native/build/draft-probe 8080 qwen4-gufo-pair qwen 78 $(cat "$dir/current.txt")
native/build/draft-probe 8080 glm-pair glm 78 $(cat "$dir/current.txt")
native/build/draft-probe 8080 glimmer-pair muse 78 $(cat "$dir/muse.txt")
native/build/draft-probe 8080 deepseek41-q2-pair deepseek 78 $(cat "$dir/current.txt")
native/build/pages --check
```

Each JSON file contains a model ID, serving alias, profile and three suites. Each row has the task name, prompt tokens, generated tokens, first and last event in seconds, finish reason, output SHA-256, verdict and reasoning character count. Parallel arrays hold the cached token counts and SHA-256 digests of the request body and reasoning. The page generator rebuilds the requests from the public fixtures and rejects an incomplete suite, a changed request or a different answer. Historical tuning charts continue to use their original data.
