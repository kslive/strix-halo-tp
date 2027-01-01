# DeepSeek · sampling and the first token

**[Русский](SAMPLING.ru.md) · [Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

[Speed](#speed) · [Short answer checks](#short-answer-checks) · [Test settings](#test-settings) · [When to send the first token](#when-to-send-the-first-token) · [Grouped sampling on the GPU](#grouped-sampling-on-the-gpu) · [Draft confidence filter](#draft-confidence-filter) · [Reproduce](#reproduce)

[GPU transfers](README.md) · [Model](../../models/deepseek-v41-flash/) · [Measurements](requests.json)

[Speed](#speed) · [Checks](#short-answer-checks) · [Settings](#test-settings) · [First token](#when-to-send-the-first-token) · [Drafts](#draft-confidence-filter) · [Reproduce](#reproduce)

## Speed

Single-stream throughput depends on how the engine selects tokens. Compare variants within each test. The tables cover **390 short replies** and **520 separate checks**.

<!-- sample-speed -->
**Deployed API, temperature and seed omitted.** Median 37.82 tok/s across 20 answers. Pooled 41.02 tok/s overall, 59.83 on code and 33.92 on prose. Matching outputs across both orders 0/10.

**Draft filter, four fresh seeds on the same ten prompts.** Fixed 60% → rising threshold (mode 7). 41.66 → 40.70 tok/s pooled. Change -2.31%. The candidate won 16/40 pairs and 4/10 tasks. Matching outputs 0/40.

The 95% bootstrap interval for the change runs from -4.36% to 0.28%. Each of 20,000 draws resamples ten tasks with replacement and keeps all four seeds together. The original seed is excluded.

<details>
<summary>Show all 39 measurements by test and variant</summary>

| Test | Variant | Median | Pooled | Code | Prose | First, ms | Same |
|---|---|---:|---:|---:|---:|---:|---:|
| greedy | base | 39.27 | 41.84 | 58.71 | 35.12 | 250 | — |
| greedy | tuned | 41.80 | 44.66 | 60.46 | 38.04 | 249 | 10/10 |
| api | base | 37.40 | 39.24 | 55.19 | 32.90 | 250 | — |
| api | width | 37.95 | 39.46 | 55.22 | 33.16 | 251 | 10/10 |
| api | explicit | 36.49 | 39.57 | 54.74 | 33.40 | 246 | 10/10 |
| draw | position | 34.52 | 36.50 | 55.79 | 29.66 | 249 | — |
| draw | narrow | 37.81 | 40.63 | 60.80 | 33.27 | 253 | 10/10 |
| draw | direct | 24.33 | 24.19 | 23.96 | 24.35 | 249 | 10/10 |
| server | base | 37.93 | 39.59 | 56.58 | 32.99 | 315 | — |
| server | tuned | 38.99 | 40.66 | 58.23 | 33.85 | 314 | 10/10 |
| agree | base | 35.49 | 38.99 | 55.67 | 32.50 | 250 | — |
| agree | tuned | 37.99 | 40.58 | 57.92 | 33.83 | 248 | 10/10 |
| random | base | 35.27 | 35.09 | 50.77 | 29.09 | 250 | — |
| random | tuned | 34.03 | 36.03 | 52.87 | 29.72 | 253 | 0/10 |
| batch | base | 37.74 | 41.04 | 57.03 | 34.58 | 299 | — |
| batch | all | 38.11 | 41.01 | 58.18 | 34.27 | 305 | 10/10 |
| batch | cap-three | 38.57 | 40.75 | 57.72 | 34.07 | 317 | 10/10 |
| batch | from-three | 38.15 | 41.01 | 58.25 | 34.25 | 305 | 10/10 |
| batch | from-four | 38.87 | 41.16 | 58.31 | 34.41 | 324 | 10/10 |
| mass | base | 38.13 | 40.21 | 57.74 | 33.45 | 312 | — |
| mass | low | 34.73 | 37.58 | 61.23 | 29.89 | 325 | 0/10 |
| mass | medium-low | 35.39 | 40.09 | 65.77 | 31.81 | 321 | 0/10 |
| mass | medium | 38.99 | 41.59 | 59.94 | 34.54 | 313 | 0/10 |
| mass | strict | 38.23 | 40.89 | 61.21 | 33.48 | 302 | 0/10 |
| mass | high | 39.46 | 40.85 | 60.09 | 33.67 | 303 | 0/10 |
| mass | all | 34.88 | 37.76 | 61.46 | 30.03 | 323 | 0/10 |
| mass | rising | 38.93 | 42.79 | 62.32 | 35.39 | 318 | 0/10 |
| repeat | base | 39.13 | 41.49 | 58.49 | 34.75 | 302 | — |
| repeat | rising | 39.15 | 42.90 | 62.42 | 35.50 | 318 | 0/10 |
| seed-a | base | 38.59 | 40.71 | 55.79 | 34.50 | 306 | — |
| seed-a | rising | 40.69 | 40.97 | 57.82 | 34.31 | 318 | 0/10 |
| seed-b | base | 39.51 | 42.25 | 61.97 | 34.85 | 304 | — |
| seed-b | rising | 38.35 | 40.94 | 58.85 | 34.03 | 321 | 0/10 |
| seed-c | base | 37.36 | 41.39 | 58.45 | 34.64 | 309 | — |
| seed-c | rising | 37.33 | 41.06 | 62.07 | 33.50 | 329 | 0/10 |
| seed-d | base | 39.33 | 42.36 | 58.97 | 35.66 | 309 | — |
| seed-d | rising | 37.62 | 39.86 | 59.81 | 32.61 | 326 | 0/10 |
| chat-a | tuned | 38.88 | 41.82 | 59.53 | 34.90 | 250 | — |
| chat-b | tuned | 36.31 | 40.26 | 60.14 | 32.99 | 249 | — |

</details>
<!-- /sample-speed -->

Each row covers four coding tasks and six prose tasks with up to 320 output tokens. The warmup is excluded. Pooled tok/s divides the total number of inter-token gaps by their total duration. First is the median time to the first token in milliseconds. SHA-256 matches refer to the first row in each test. Different samplers can produce different answers with the same seed.

## Short answer checks

The digest covers visible text and tool calls. Reasoning length can vary for identical final answers. The four basic checks cover arithmetic, a tool call, letter case and structured output. Then the same 24 questions run with reasoning off and on. This small regression suite supports only limited conclusions about overall model quality.

<!-- sample-grade -->
| Test | Variant | Basics | Direct | Thinking | Same |
|---|---|---:|---:|---:|---:|
| greedy | base | 3/4 | 15/24 | 24/24 | — |
| greedy | tuned | 3/4 | 15/24 | 24/24 | 52/52 |
| server | base | 3/4 | 15/24 | 24/24 | — |
| server | tuned | 3/4 | 15/24 | 24/24 | 52/52 |
| agree | base | 3/4 | 15/24 | 24/24 | — |
| agree | tuned | 3/4 | 15/24 | 24/24 | 52/52 |
| random | base | 3/4 | 14/24 | 24/24 | — |
| random | tuned | 3/4 | 14/24 | 24/24 | 44/52 |
| repeat | base | 3/4 | 15/24 | 24/24 | — |
| repeat | rising | 3/4 | 15/24 | 24/24 | 51/52 |
<!-- /sample-grade -->

## Test settings

- `chat-a` and `chat-b` used the deployed API. The C++ client disabled reasoning and omitted the temperature and seed fields. Use [the build with first-token agreement](combined/), `--ds-width 2 --ds-ahead 4 --ds-split-ahead 2` and `--temperature server` without `--seed`. Run `short-forward` and then `short-reverse`. Exclude warm-up.

- `greedy` sends temperature 0 and seed 104729. `base` uses the original settings. `tuned` enables adaptive draft width (mode 2) and up to 8 MiB of read-ahead (mode 4).
- `server` keeps the seed and omits the temperature field. Gufo defaults to 1. Both variants in this test use the [first-token patch](preview.patch). The adaptive width controller stays idle for the standard stochastic verifier.
- `draw` tests [position-based sampling](draw.patch) with the same seed and no read-ahead. The `api` group uses the ordinary sampler. `width` requests mode 2, and `explicit` also sets temperature 1. The `position` and `narrow` variants use a random draw per token position with width modes 2 and 0 respectively. `direct` evaluates one target row at a time.
- `agree` tests the [first-token check](agree.patch) with the same settings as `server`. We ran `tuned` first and list the baseline first in the table.
- `random` repeats `agree` with the ten speed tasks in reverse order and both temperature and seed omitted. Outputs may differ, so use these rates as a guide for clients with default settings.

### Effects of each change

With the first-token check active, read-ahead improved pooled throughput from **38.99 to 40.58 tok/s**. Across the ten tasks, code reached **57.92 tok/s** and prose **33.83** with a fixed seed and the server’s default temperature.

With temperature omitted, reading up to **8 MiB** raised pooled throughput from **39.59 to 40.66 tok/s**. The `tuned` variant won 8 of 10 pairs. All ten replies and all 52 answers from the separate checks matched. The test used a fixed seed.

Omitting temperature and sending `1` produced **10 matching replies out of 10** with the fixed seed. The two runs delivered 39.46 and 39.57 tok/s. The width setting was inactive in both.

With position-based draws, the original width controller reached **40.63 tok/s**. Width mode 2 reached 36.50 and single-row evaluation reached 24.19. All three produced identical replies on this set. Switching samplers changed all ten replies, so the speed difference across samplers cannot be attributed to an implementation change alone.

Without a seed both builds solved **14 of 24** direct tasks and **24 of 24** with reasoning. Throughput was 36.03 tok/s for `tuned` and 35.09 for `base`. Every speed-test pair differed in content, so this comparison cannot isolate the effect of the engine change.

## When to send the first token

With unfiltered sampling on two GPUs, Gufo can preview a device draw and select a different token on the host in the first DSpark cycle. The scheduler checks the two values and aborts the stream on a mismatch. The original build failed on the first direct question after the short tasks with server defaults. The tables exclude that incomplete run.

The [C++ change](preview.patch) defers the first emission until the decoder chooses a token for this combination of settings. It preserves the scheduler check, temperature, seed and all other preview paths.

[The second patch](agree.patch) compares the device draw with a host draw on a copy of the sampler. It sends a matching token immediately and waits for the decoder on disagreement. Both profiles saw seven disagreements among 65 requests including warm-ups. Across 124 measured replies the outputs and finish reasons matched deferred delivery. On the ten tuned speed tasks median first-token latency fell from 314 to 248 ms.

### Short completions

The `edges` array in [the data](requests.json) covers two prompts at output limits of 1, 2, 6 and 7 tokens with the tuned profile. Each of four seeds ran at temperature 1 and with the field omitted. All 32 pairs had matching digests, token counts and finish reasons. Eight additional requests omitted both fields. All 72 streams completed successfully. These intentionally truncated replies test transmission and sampling only.

## Grouped sampling on the GPU

The [patch](batch.patch) sends independent rows to a single [HIP kernel](strix_batch.hip.cpp). The decoder preserves the original sequence of random draws. It reuses a result only when the temperature and both draws match. Otherwise it recomputes that row using the original path. A rejected proposal can leave the rest of the block unused.

On each Radeon the [differential test](check_batch.hip.cpp) matched the scalar path for 1,296 blocks and 4,896 rows, covering proposal acceptance, residual sampling and degenerate cases. The table shows median **microseconds** over 100 timed runs after four warm-ups, alternating order. Vocabulary size was 129,280. This test completes every row in the block.

| Rows | GPU 1 serial | Grouped | GPU 2 serial | Grouped |
|---:|---:|---:|---:|---:|
| 2 | 202.30 | 156.89 | 203.79 | 156.37 |
| 3 | 289.63 | 179.97 | 289.67 | 179.20 |
| 4 | 389.36 | 195.94 | 388.61 | 194.60 |
| 5 | 471.82 | 219.69 | 471.80 | 218.90 |
| 6 | 583.40 | 244.86 | 582.72 | 243.69 |

On complete responses `from-four` reached **41.16 vs 41.04 tok/s** pooled, winning seven of ten pairs. Code rose from 57.03 to 58.31 and prose fell from 34.58 to 34.41. Of the 1,029 eligible blocks seen in `all`, 508 had four or more rows. All 50 responses matched the reference digests, token counts and finish reasons under the same settings. The **0.28%** difference in a single pass is small, so grouping remains experimental.

For `batch`, set `V=batch` and append `--defer-preview` to the patch command on both hosts. Check the kernel with `bash "$D/check.sh" --hip "$G"` before building. Use `--ds-width 2 --ds-ahead 4` and `--ds-batch N`. Values 0–4 follow the speed table order. Mode 1 groups every row, mode 2 caps the group at three, and modes 3 and 4 require at least three or four rows, respectively. We ran 2, 0, 1, 3, 4 at the server temperature with seed 104729.

## Draft confidence filter

The [sampled draft patch](mass.patch) changes how many proposals the target verifies. At each position a [threshold](strix_mass.hpp) applies to the most probable token in the draft distribution. The first miss discards the remaining tail. The target still verifies each retained proposal. Different widths consume random draws differently, so replies can differ even with a fixed seed.

Use `V=mass` with `--defer-preview`, `--ds-width 2 --ds-ahead 4` and `--ds-mass N`. Values 0–7 follow the table order. The thresholds for modes 0–6 are 60%, 15%, 30%, 45%, 75%, 85% and 0%. Mode 7 raises the threshold with position from 20% to 75%. Run order was 2, 0, 4, 3, 1, 5, 7, 6.

The ROCm sampler rounds the leading draft probability to 1 when it reaches 70%. As a result, both the 75% and 85% filters choose the same prefix. Their ten outputs matched. The 15% and 0% runs also returned the same ten outputs in this sample.

We picked mode 7, the fastest by pooled rate on the first seed (40.21 → 42.79 tok/s, 9/10 wins). Retesting in reverse gave 41.49 → 42.90 tok/s. Each mode reproduced its own ten outputs. Both modes passed 3 of 4 basic checks. Each answered 15 of 24 questions correctly with reasoning off and 24 of 24 with reasoning on. Keep the default 60% filter. On the four additional seeds, the candidate was 1.51% faster on code and 3.75% slower on prose. The overall rate fell on three of the four seeds. All forty pairs produced different outputs, so this comparison also includes variation in the generated content.

To reproduce the second round, run mode 7 and then mode 0. Keep `--temperature server --seed N` and use this sequence of short suites. Warm up once per mode before the first short suite. For `smoke` and `quality` use seed 104729.

| Series | N | Suite |
|:--|--:|:--|
| `repeat` | 104729 | `short-reverse` |
| `seed-a` | 31337 | `short-forward` |
| `seed-b` | 424242 | `short-reverse` |
| `seed-c` | 999983 | `short-forward` |
| `seed-d` | 1234567 | `short-reverse` |

## Reproduce

Follow the [build instructions](README.md#reproduce). For the `server` test append `--defer-preview` to `bash "$D/apply.sh" "$G" "$V"` on both hosts. Use `--ds-width 0 --ds-ahead 0` for the baseline and `--ds-width 2 --ds-ahead 4` for the second run. Restart the engine between settings.

For `agree` and `random`, use `V=ahead` with `--agree-preview`. For `random` remove `--seed 104729` and use `short-reverse` in place of `short-forward`. Keep `--temperature server` to omit the field. Run all 72 probes with `native/build/bench --model deepseek-v41-flash --family deepseek --suite edges --out edges.jsonl`.

For `api` and `draw`, use `V=draw` with no preview flag. Use `--ds-draw 0` for `base`, `width` and `explicit`, 1 for `position` and `narrow`, and 2 for `direct`. Set `--ds-width 0` for `base` and `narrow`, and 2 for the others. Only `explicit` sets temperature 1.

~~~bash
# Run on rank 0
temperature=server
for suite in short-forward smoke quality; do
  native/build/bench --model deepseek-v41-flash --family deepseek \
    --suite "$suite" --temperature "$temperature" --seed 104729 \
    --out "$ROOT/ds-$temperature-$suite.jsonl"
done
~~~

Set `temperature=0` for `greedy`. Use a fresh output filename for each run. Switch from `--out FILE` to `--plan` to inspect the settings. Rebuild the benchmark and HTTP client together. An earlier client could insert temperature zero when the field was absent. The new client preserves explicit requests to use server defaults.
