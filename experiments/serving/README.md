# Original C++ API benchmark

**[Русский](README.ru.md) · [Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

[Raw timings](streams.json) · [Router](../../native/router/) · [Verification](../../native/src/serving.cpp)

**[Current API medians for all eight models](../../README.md#models)** · This page records the first full API run after switching serving and monitoring to C++. We checked the request path and model changes with two Radeon 8060S GPUs serving one response at a time.

## Generation speed

**Reference** uses each model’s original paired measurement, except for DeepSeek, which uses its [deployment series](../../models/deepseek-v41-flash/deployed.json). **C++ API** preserves this historical run.

Rates are tokens per second. **Reference** and **C++ API** are medians of individual answers in separate runs. **Pooled** uses the total decode time of the new run. **TTFT** is the median wait for the first token with a warm model.

<!-- speeds -->
| Model | Reference | C++ API | Pooled | TTFT |
| :-- | --: | --: | --: | --: |
| [Qwen4 35B A3B](../../models/qwen4-35b-a3b/) | 121.67 | **119.18** | 124.51 | 62 ms |
| [Qwen4 35B Uncensored](../../models/qwen4-35b-a3b-uncensored/) | 120.29 | **120.28** | 126.88 | 62 ms |
| [Qwen3.8 Flash Next Q2](../../models/qwen38-flash-next-q2/) | 90.06 | **90.61** | 92.46 | 185 ms |
| [Qwen3.8 Flash Next Q4](../../models/qwen38-flash-next-q4/) | 74.62 | **75.06** | 78.05 | 181 ms |
| [DeepSeek V4.1 Flash](../../models/deepseek-v41-flash/) | 42.95 | **38.92** | 42.29 | 250 ms |
| [Muse Glimmer 1.5 30B](../../models/muse-glimmer-15-30b/) | 39.32 | **37.87** | 43.92 | 400 ms |
| [GLM-5.3 Flash](../../models/glm53-flash/) | 35.02 | **35.44** | 35.24 | 654 ms |
| [Qwen3.8 27B](../../models/qwen38-27b/) | 32.91 | **33.49** | 34.72 | 324 ms |
<!-- /speeds -->

The differences between columns include ordinary run-to-run variation. To isolate the router, we also [sent matching requests to two routers on one loaded DeepSeek](../stream-languages/#router-pair). That test found no consistent change in generation speed. The [Gufo loader](../deepseek-load/) affects startup and has a separate test.

## Code and prose

Both speed columns below use medians. **≥50 tok/s** counts individual answers. **Same reply** compares visible text digests across the two passes of this run. Glimmer has a single pass in both the reference and the repeat.

<!-- split -->
| Model | Code | Prose | ≥50 tok/s | Same reply |
| :-- | --: | --: | --: | --: |
| [Qwen4 35B A3B](../../models/qwen4-35b-a3b/) | 184.41 | 106.13 | 20/20 | 10/10 |
| [Qwen4 35B Uncensored](../../models/qwen4-35b-a3b-uncensored/) | 178.74 | 109.54 | 20/20 | 10/10 |
| [Qwen3.8 Flash Next Q2](../../models/qwen38-flash-next-q2/) | 135.29 | 73.43 | 20/20 | 10/10 |
| [Qwen3.8 Flash Next Q4](../../models/qwen38-flash-next-q4/) | 105.37 | 65.83 | 20/20 | 10/10 |
| [DeepSeek V4.1 Flash](../../models/deepseek-v41-flash/) | 59.11 | 37.34 | 8/20 | 10/10 |
| [Muse Glimmer 1.5 30B](../../models/muse-glimmer-15-30b/) | 93.09 | 34.16 | 4/10 | — |
| [GLM-5.3 Flash](../../models/glm53-flash/) | 43.66 | 31.15 | 0/20 | 10/10 |
| [Qwen3.8 27B](../../models/qwen38-27b/) | 54.47 | 28.56 | 6/20 | 10/10 |
<!-- /split -->

This measures repeatability on fixed prompts. The [quality tests](../../RESULTS.md) and [code repairs](../repair/) check correctness separately.

## Both stations

Each pair of numbers shows **station A / station B**. GPU activity is the mean busy percentage. Free memory is the lowest Linux `MemAvailable` reading. Peak temperature is the highest `temp1_input` value reported by the GPU sensor. All four RDMA lanes carried traffic, with zero new lost frames in the sampled intervals.

<!-- devices -->
| Model | GPU % | Free GiB | Peak °C | RDMA GB |
| :-- | --: | --: | --: | --: |
| [Qwen4 35B A3B](../../models/qwen4-35b-a3b/) | 94 / 92 | 94.2 / 93.3 | 72 / 65 | 17.91 |
| [Qwen4 35B Uncensored](../../models/qwen4-35b-a3b-uncensored/) | 94 / 93 | 94.9 / 94.1 | 72 / 66 | 17.67 |
| [Qwen3.8 Flash Next Q2](../../models/qwen38-flash-next-q2/) | 98 / 90 | 95.0 / 93.6 | 79 / 72 | 22.24 |
| [Qwen3.8 Flash Next Q4](../../models/qwen38-flash-next-q4/) | 99 / 91 | 74.9 / 73.5 | 77 / 67 | 22.72 |
| [DeepSeek V4.1 Flash](../../models/deepseek-v41-flash/) | 97 / 89 | 15.3 / 19.8 | 76 / 67 | 94.42 |
| [Muse Glimmer 1.5 30B](../../models/muse-glimmer-15-30b/) | 99 / 99 | 99.8 / 98.5 | 75 / 72 | 38.37 |
| [GLM-5.3 Flash](../../models/glm53-flash/) | 99 / 97 | 10.2 / 10.5 | 83 / 75 | 173.84 |
| [Qwen3.8 27B](../../models/qwen38-27b/) | 99 / 99 | 82.7 / 82.1 | 84 / 72 | 37.00 |
<!-- /devices -->

[Device measurements](devices.json) cover the part of each run between the first whole second after warm-up and the last whole second before the next switch. We sampled at 4 Hz. RDMA traffic is the sum of received and transmitted bytes observed on A, divided by one billion. The other end sees the same transfers. The Ethernet counters include control traffic. Sensor power covers the device reading only. Wall power requires an external meter.

## Reproduce the check

[Build the tools](../../native/) and [bring up the model](../../docs/RUN.md). With a compatible local API, set the port and alias to match your server. Use a new directory for the output and keep other requests off the server.

~~~sh
set -eu
out=$(mktemp -d)
model=deepseek-v41-flash
native/build/bench --model "$model" --family deepseek --suite speed --plan > "$out/requests.jsonl"
native/build/measure 18080 "$model" < "$out/requests.jsonl" > "$out/answers.jsonl"
~~~

The [fixed prompts](../../bench/prompts.json) use temperature zero with thinking disabled. Use `--family qwen` for Qwen, `glm` for GLM and `muse` for Glimmer. Exclude the first warm-up of each model. Keep the 320-token responses in order, first forward and then reverse. Glimmer uses the reverse order alone. The rates use 319 token intervals divided by elapsed time from the first to last token.

The original collection ran on the first station using the same C++ stream client inside the deployed binary. It checked the active profile, queue and last completion time between calls. Timings are in seconds. `same` is null until a task repeats. We retained only counters, timings and digest comparisons.

To recompute the saved tables offline, run `native/build/serving` or `native/build/serving --ru`. Run `native/build/pages --check` to verify both pages.
