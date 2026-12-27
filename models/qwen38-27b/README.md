# Qwen3.8-27B · UD-Q4_K_XL

[All measurements](../../README.md) · [Raw timings](measurements.json) · [Source patch](../../engines/gufo/engine.patch)

## One response at a time

| Hardware | Median tok/s | Pooled tok/s | Median TTFT | Exact / 24 | Thinking / 24 |
| :-- | --: | --: | --: | --: | --: |
| Single | 26.14 | 26.99 | 332 ms | 11 | 24 |
| Pair | 32.91 | 34.12 | 327 ms | 11 | 24 |

Median decode improved **+25.89%** over the measured single-station run. Each run used 20 sequential generations of exactly 320 output tokens. The two accuracy columns use a separate set of 24 strict checks in each mode.

## Near the context limit

The configured window was 262,144 tokens. A separate input with 260,842 tokens produced 320 output tokens at 16.72 tok/s. This checks capacity and decode speed. It does not establish accuracy across the whole context.

## Engine

Use the [pinned source preparation steps](../../README.md#engine-patches) for `gufo`. The two machines must use matching weights and compatible binaries. See the [method](../../README.md#measurement-method) for the controls.
