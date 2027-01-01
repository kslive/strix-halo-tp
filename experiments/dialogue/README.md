# Switching conversation branches

**[Русский](README.ru.md) · [Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

[Generation](../verified-drafts/)

**One request at a time, temperature 0.** We measure the first visible text at the loopback client. Reasoning-only chunks do not end the timer. Both runs use the same binary, weights, quantization and context capacity.

<picture>
    <source media="(max-width: 600px)" srcset="../../assets/dialogue-time-small-vc1d431e4edd5.svg">
    <img alt="Median wait for text across 9 direct replies and 5 changes of branch, with and without extra snapshots." src="../../assets/dialogue-time-v0d82d3bfe7fa.svg">
</picture>

<!-- dialog-table -->
| Model | GiB | Correct | Reuse | Direct, s | Branch, s | All 14, s |
| :-- | --: | --: | --: | --: | --: | --: |
| Muse Glimmer 1.5 30B | 2 | 20/20 | 9 → 14 | 0.213 → 0.220 | 3.183 → 0.229 | 0.229 → 0.221 |
| Qwen3.8 27B | 2 | 20/20 | 9 → 12 | 0.318 → 0.338 | 8.744 → 8.475 | 0.320 → 0.340 |
| Qwen3.8 Flash Next Q2 | 2 | 20/20 | 9 → 14 | 0.144 → 0.163 | 4.284 → 0.197 | 0.146 → 0.165 |
| Qwen3.8 Flash Next Q4 | 2 | 20/20 | 9 → 14 | 0.159 → 0.176 | 4.336 → 0.209 | 0.160 → 0.177 |
| Qwen4 35B A3B | 8 | 20/20 | 9 → 14 | 0.094 → 0.108 | 2.770 → 0.123 | 0.095 → 0.108 |
| Qwen4 35B Uncensored | 8 | 20/20 | 9 → 14 | 0.094 → 0.109 | 2.761 → 0.122 | 0.094 → 0.109 |
| DeepSeek V4.1 Flash | 2 | 20/20 | 9 → 14 | 0.162 → 0.164 | 2.403 → 0.165 | 0.165 → 0.164 |

| Model | New and changed, s | AB, s | BA, s | Total, s | Saved |
| :-- | --: | --: | --: | --: | --: |
| Muse Glimmer 1.5 30B | 4.377 → 4.395 | 25.37 → 18.12 | 22.35 → 17.97 | 47.72 → 36.09 | **24.4%** |
| Qwen3.8 27B | 8.447 → 8.624 | 56.01 → 47.73 | 47.59 → 39.69 | 103.61 → 87.42 | **15.6%** |
| Qwen3.8 Flash Next Q2 | 4.220 → 4.333 | 26.86 → 15.26 | 22.49 → 15.20 | 49.36 → 30.46 | **38.3%** |
| Qwen3.8 Flash Next Q4 | 4.262 → 4.419 | 27.23 → 15.44 | 22.96 → 15.46 | 50.18 → 30.90 | **38.4%** |
| Qwen4 35B A3B | 2.747 → 2.798 | 17.42 → 9.79 | 14.82 → 9.72 | 32.25 → 19.51 | **39.5%** |
| Qwen4 35B Uncensored | 2.730 → 2.794 | 17.38 → 9.68 | 14.61 → 9.79 | 31.99 → 19.47 | **39.1%** |
| DeepSeek V4.1 Flash | 2.356 → 2.396 | 17.98 → 9.87 | 13.91 → 10.74 | 31.89 → 20.60 | **35.4%** |
<!-- /dialog-table -->

Read each pair from left to right. A uses the live session alone. B adds RAM snapshots. **Reuse** counts follow-ups with at least one reused input token out of 14. The other columns of the first table show median seconds to visible text. Nine requests directly extend the preceding history. Five fork it or return to an older branch. The C++ reader checks the message prefixes to classify each case.

In the second table the first timing is the median for six new or corrected prompts. AB and BA give total seconds for each run order. Totals include all 20 turns, including errors. A process restart and one warm-up per run are outside the timer. The samples are small. A fast branch switch can reduce total time even if a typical direct reply takes longer.

## Why the first turn can cost more

The server still reads a new prompt and can spend additional time saving state. A hit restores some of that state on a later turn. Changing an early line can invalidate nearly the entire prefix. RAM limits apply per server process. Actual occupancy can be lower than the configured limit. No disk cache is requested.

A synthetic manifest has 384 invoice references. The client asks about different rows, switches lists, forks an earlier conversation and changes row 12 before asking for its new value. The next message includes a canonical reply, so a model error cannot change later input. The test compares response hashes, reasoning hashes, token counts, tool calls and finish reasons. It checks each reference separately. Identical answers can include identical mistakes.

The two settings produced matching responses for all published pairs. The timing gate for a new setting requires a reduction of more than 15% in median visible latency across all 14 follow-ups, more than 10% in total follow-up time, more than 8% in each order and more than 4% across all turns in each order. Rows marked “measurement only” show the trade-off and do not recommend changing the setting.

The comparison also requires all six new or corrected lookups to pass, at least 18 of 20 correct replies, no new swap writes, at least 6 GiB of system memory available and at least 3 GiB of GTT headroom per host. We sample memory before and after each batch, so peaks may differ. Reuse depends on traffic, branch depth and context size. Only enable snapshots when server memory can be retained across requests.

## Reproduce the comparison

<!-- profiles -->

| Profile | MODEL | FAMILY | GiB | Status | SET |
| :-- | :-- | :-- | --: | :-- | --: |
| [Qwen4 35B A3B](../../models/qwen4-35b-a3b/) | qwen4-gufo-pair | qwen | 8 | existing | 692 / 437 |
| [Qwen4 35B Uncensored](../../models/qwen4-35b-a3b-uncensored/) | qwen4-uncensored-pair | qwen | 8 | existing | 692 / 437 |
| [Qwen3.8 Flash Next Q4](../../models/qwen38-flash-next-q4/) | qwen-quality-pair | qwen | 2 | measurement only | 692 / 437 |
| [Qwen3.8 Flash Next Q2](../../models/qwen38-flash-next-q2/) | qwen-fast-pair | qwen | 2 | measurement only | 692 / 437 |
| [Qwen3.8 27B](../../models/qwen38-27b/) | qwen-27b-pair | qwen | 2 | measurement only | 692 / 437 |
| [DeepSeek V4.1 Flash](../../models/deepseek-v41-flash/) | deepseek41-q2-pair | deepseek | 2 | measurement only | 692 / 437 |
| [Muse Glimmer 1.5 30B](../../models/muse-glimmer-15-30b/) | glimmer-pair | muse | 2 | measurement only | 692 / 437 |

<!-- /profiles -->

**GLM 5.3 Flash.** The first control run completed all 10 requests. With a 2 GiB snapshot budget the test server dropped the fourth request at the first fork (`invalid sender`). Only complete comparisons appear in the tables and chart. Keep the default setting on this GLM 5.3 build.

Build the [native tools](../../docs/BUILD.md) and follow a linked profile for the engine on each host. Keep every other flag fixed. Replace the existing `--cache-ram-bytes` value on both ranks. For the control use `off` or `1` for GLM. For prefix reuse use `2147483648` (2 GiB) or `8589934592` (8 GiB), as listed. The 8 GiB profiles already support prefix reuse. Their comparison switches it off for the control.

Use the table above for `MODEL`, `FAMILY` and the two `SET` numbers. On the first station point `PORT` to the loopback server and start in the repository root. Start a fresh pair for each run. Run [chat.txt](chat.txt) first without snapshots and then with them. Run [again.txt](again.txt) with the second set first on then off. Preserve the order of the turns inside a file.

~~~bash
set -eu
ORDER=chat
native/build/draft-probe "$PORT" "$MODEL" "$FAMILY" "$SET" $(cat "experiments/dialogue/$ORDER.txt")
~~~

The [results](results/) include individual timings and memory readings. `native/build/pages --check` regenerates every request hash and checks both reports and the figures. The timing runs use only synthetic data.
