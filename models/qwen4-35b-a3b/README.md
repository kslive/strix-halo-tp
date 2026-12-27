# Qwen4-35B-A3B · UD-Q4_K_XL

[All measurements](../../README.md) · [Raw timings](measurements.json) · [Source patch](../../engines/gufo/engine.patch)

## One response at a time

| Hardware | Median tok/s | Pooled tok/s | Median TTFT | Exact / 24 | Thinking / 24 |
| :-- | --: | --: | --: | --: | --: |
| Single | 101.32 | 106.11 | 50 ms | 8 | 23 |
| Pair | 121.67 | 126.06 | 67 ms | 6 | 21 |

Median decode improved **+20.09%** over the measured single-station run. Each run used 20 sequential generations of exactly 320 output tokens. The two accuracy columns use a separate set of 24 strict checks in each mode.

## Longer outputs

On ten separate tasks with variable output lengths, the median changed from 173.50 to 208.49 tok/s. Output lengths spanned 411–1181 tokens across both runs. These results are excluded from the fixed-length table. The pair lost 2 standard exact-match checks. Compare the quality columns when selecting a profile.

## Near the context limit

The configured window was 1,048,576 tokens. A separate input with 1,045,294 tokens produced 320 output tokens at 89.58 tok/s. This checks capacity and decode speed. It does not establish accuracy across the whole context.

## Engine

Use the [pinned source preparation steps](../../README.md#engine-patches) for `gufo`. The two machines must use matching weights and compatible binaries. See the [method](../../README.md#measurement-method) for the controls.
