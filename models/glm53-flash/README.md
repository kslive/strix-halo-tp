# GLM-5.3 Flash · AJ-IQ2_XXS

[All measurements](../../README.md) · [Raw timings](measurements.json) · [Source patch](../../engines/laguna/engine.patch)

## One response at a time

| Hardware | Median tok/s | Pooled tok/s | Median TTFT | Exact / 24 | Thinking / 24 |
| :-- | --: | --: | --: | --: | --: |
| Single | 20.34 | 21.92 | 787 ms | 11 | 21 |
| Pair | 34.13 | 34.23 | 664 ms | 11 | 21 |

Median decode improved **+67.83%** over the measured single-station run. Each run used 20 sequential generations of exactly 320 output tokens. The two accuracy columns use a separate set of 24 strict checks in each mode.

## Near the context limit

The configured window was 1,048,576 tokens. A separate input with 1,045,294 tokens produced 320 output tokens at 15.84 tok/s. This checks capacity and decode speed. It does not establish accuracy across the whole context.

## Engine

Use the [pinned source preparation steps](../../README.md#engine-patches) for `laguna` and its Gufo dependency. The two machines must use matching weights and compatible binaries. See the [method](../../README.md#measurement-method) for the controls.
