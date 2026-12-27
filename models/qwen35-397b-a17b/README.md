# Qwen3.5-397B-A17B · UD-IQ4_XS

[All measurements](../../README.md) · [Raw timings](measurements.json) · [Source patch](../../engines/llama-qwen/engine.patch)

## One response at a time

| Hardware | Median tok/s | Pooled tok/s | Median TTFT | Exact / 24 | Thinking / 24 |
| :-- | --: | --: | --: | --: | --: |
| Pair | 24.82 | 24.33 | 833 ms | 17 | 24 |

Only the pair has a measured run for this checkpoint. No single-station ratio is available. Each run used 20 sequential generations of exactly 320 output tokens. The two accuracy columns use a separate set of 24 strict checks in each mode.

## Near the context limit

The configured window was 262,144 tokens. A separate input with 260,842 tokens produced 320 output tokens at 11.94 tok/s. This checks capacity and decode speed. It does not establish accuracy across the whole context.

## Engine

Use the [pinned source preparation steps](../../README.md#engine-patches) for `llama-qwen`. The two machines must use matching weights and compatible binaries. See the [method](../../README.md#measurement-method) for the controls.
