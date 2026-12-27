# Muse Glimmer 1.5 30B · INT4

[All measurements](../../README.md) · [Raw timings](measurements.json) · [Source patch](../../engines/muse/engine.patch)

## One response at a time

| Hardware | Median tok/s | Pooled tok/s | Median TTFT | Exact / 24 | Thinking / 24 |
| :-- | --: | --: | --: | --: | --: |
| Single | 31.33 | 33.34 | 350 ms | 11 | 24 |
| Pair | 39.32 | 41.82 | 354 ms | 11 | 24 |

Median decode improved **+25.48%** over the measured single-station run. Each run used 10 sequential generations of exactly 320 output tokens. The two accuracy columns use a separate set of 24 strict checks in each mode.

## Near the context limit

The configured window was 1,048,576 tokens. A separate input with 1,045,426 tokens produced 320 output tokens at 12.12 tok/s. This checks capacity and decode speed. It does not establish accuracy across the whole context.

## Engine

Use the [pinned source preparation steps](../../README.md#engine-patches) for `muse` and its Gufo dependency. The two machines must use matching weights and compatible binaries. See the [method](../../README.md#measurement-method) for the controls.
