# Qwen3.8 Flash Next · GSQ-RCO Q2_0

[All measurements](../../README.md) · [Raw timings](measurements.json) · [Source patch](../../engines/gufo/engine.patch)

## One response at a time

| Hardware | Median tok/s | Pooled tok/s | Median TTFT | Exact / 24 | Thinking / 24 |
| :-- | --: | --: | --: | --: | --: |
| Single | 65.87 | 71.34 | 243 ms | 11 | 24 |
| Pair | 90.06 | 92.45 | 186 ms | 11 | 24 |

Median decode improved **+36.72%** over the measured single-station run. Each run used 20 sequential generations of exactly 320 output tokens. The two accuracy columns use a separate set of 24 strict checks in each mode.

## Near the context limit

The configured window was 262,144 tokens. A separate input with 260,842 tokens produced 320 output tokens at 72.94 tok/s. This checks capacity and decode speed. It does not establish accuracy across the whole context.

## Engine

Use the [pinned source preparation steps](../../README.md#engine-patches) for `gufo`. The two machines must use matching weights and compatible binaries. See the [method](../../README.md#measurement-method) for the controls.
