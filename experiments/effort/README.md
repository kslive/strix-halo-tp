# Selecting reasoning effort

**[Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

[Measured responses](checks.json) · [OMP model fields](omp-fields.json) · [C++ observer](../../native/events/)

Eight models, seven reasoning settings, one forced tool per model. The same models also passed 448 serialization checks across four clients (8 × 7 × 2 tool configurations × 4). Serialization checks have no GPU cost and count separately from the 64 model requests.

| Model | minimal / low | medium | high | xhigh | max |
| :-- | --: | --: | --: | --: | --: |
| [Qwen4 35B](../../models/qwen4-35b-a3b/) | Low | High | High | XHigh | XHigh |
| [Qwen4 35B uncensored](../../models/qwen4-35b-a3b-uncensored/) | Low | High | High | XHigh | XHigh |
| [Qwen3.8 27B](../../models/qwen38-27b/) | Low | Medium | XHigh | XHigh | XHigh |
| [Qwen3.8 Flash Q2](../../models/qwen38-flash-next-q2/) | Low | Medium | XHigh | XHigh | XHigh |
| [Qwen3.8 Flash Q4](../../models/qwen38-flash-next-q4/) | Low | Medium | XHigh | XHigh | XHigh |
| [Muse Glimmer](../../models/muse-glimmer-15-30b/) | 8 | 32 | 256 | 512 | 512 |
| [GLM 5.3 Flash](../../models/glm53-flash/) | low | high | high | max | max |
| [DeepSeek 1214](../../models/deepseek-v41-flash/) | 50 | 75 | 75 | 75 | 100 |

These are backend settings read from the corresponding implementations. The numbers for Muse and DeepSeek are model-specific controls. A number is not a measured token count. Several UI options map to the same setting. Off disables thinking separately.

## Check the request

Merge the [example fields](omp-fields.json) into the model entry in the OMP provider configuration. Keep the existing model ID, API, URL and credentials. This was checked with OMP 18.13.2 and 19.6.1. Use the template that matches the deployed engine. On the wire the relevant parts for a thinking request are

```json
{"chat_template_kwargs":{"enable_thinking":true,"reasoning_effort":"low"}}
```

For off send `{"chat_template_kwargs":{"enable_thinking":false}}` and omit the effort. Verify the actual payload with and without tools. Some clients also emit a matching top-level effort.

## What passed

On a short 17 × 26 task, all 56 responses used the expected reasoning switch. All 48 thinking responses returned exactly 442. Five of eight off responses did so. The uncensored Qwen and GLM included extra formatting or text. Flash Q4 gave an incorrect result. All eight low-effort tool checks passed. Three strict misses out of 64 are included in the data.

Only the presence and length of reasoning fields are recorded. The calculation does not measure difficult reasoning ability. Timing here includes the whole short request and should not be used to rank long-form decode speed.
