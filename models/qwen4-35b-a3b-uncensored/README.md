# Qwen4-35B-A3B Uncensored · UD-Q4_K_XL

[All measurements](../../README.md) · [Raw timings](measurements.json) · [Source patch](../../engines/gufo/engine.patch)

## One response at a time

| Hardware | Median tok/s | Pooled tok/s | Median TTFT | Exact / 24 | Thinking / 24 |
| :-- | --: | --: | --: | --: | --: |
| Single | 104.66 | 108.12 | 50 ms | 10 | 21 |
| Pair | 120.29 | 127.38 | 65 ms | 8 | 22 |

Median decode improved **+14.94%** over the measured single-station run. Each run used 20 sequential generations of exactly 320 output tokens. The two accuracy columns use a separate set of 24 strict checks in each mode.

## Longer outputs

On ten separate tasks with variable output lengths, the median changed from 171.03 to 216.97 tok/s. Output lengths spanned 384–1162 tokens across both runs. These results are excluded from the fixed-length table. The pair lost 2 standard exact-match checks. Compare the quality columns when selecting a profile.

## Near the context limit

The configured window was 1,048,576 tokens. A separate input with 1,045,294 tokens produced 320 output tokens at 84.55 tok/s. This checks capacity and decode speed. It does not establish accuracy across the whole context.

## Engine

Use the [pinned source preparation steps](../../README.md#engine-patches) for `gufo`. The two machines must use matching weights and compatible binaries. See the [method](../../README.md#measurement-method) for the controls.
