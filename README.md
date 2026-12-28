![Strix Halo TP. Two MS-S1 MAX computers sharing one generation.](assets/strix-halo-vbbb0dd61bfc1.svg)

<div align="center">

**[Русский](README.ru.md) · [Models](MODELS.md) · [Build](docs/BUILD.md) · [Run](docs/RUN.md) · [Experiments](LAB.md)**

</div>

Two **128 GB MS-S1 MAX** systems generate one answer together. The engines split the work between two Radeon 8060S GPUs over direct USB4 links. Each result below measures one stream.

**[New C++/HIP measurements](experiments/read-ahead/)** · Two-host speeds before and after tuning weight reads, with separate checks on long replies and unseen prompts.

## Models

<a href="RESULTS.md">
  <picture>
    <source media="(max-width: 600px)" srcset="assets/throughput-small-vc43300717a86.svg">
    <img alt="Median tokens per second on eight models, including DeepSeek V4.1 Flash at 1M context." src="assets/throughput-v3ead0f2b0f94.svg">
  </picture>
</a>

Each model links to its settings and raw timings. The source links open the engine changes.

<!-- models -->
| Model · context | tok/s | Source |
| :-- | --: | :-- |
| [Qwen4 35B A3B](models/qwen4-35b-a3b/) · 1M | **121.67** | [RX4](engines/gufo/rx4.patch) |
| [Qwen4 35B Uncensored](models/qwen4-35b-a3b-uncensored/) · 1M | **120.29** | [Gufo](engines/gufo/engine.patch) |
| [Qwen3.8 Flash Next Q2](models/qwen38-flash-next-q2/) · 256K | **90.06** | [RX4](engines/gufo/rx4.patch) |
| [Qwen3.8 Flash Next Q4](models/qwen38-flash-next-q4/) · 256K | **74.62** | [RX4](engines/gufo/rx4.patch) |
| [DeepSeek V4.1 Flash](models/deepseek-v41-flash/) · 1M | **42.95** | [DSpark](experiments/deepseek-overlap/) |
| [Muse Glimmer 1.5 30B](models/muse-glimmer-15-30b/) · 1M | **39.32** | [Muse](engines/muse/engine.patch) |
| [GLM-5.3 Flash](models/glm53-flash/) · 1M | **35.02** | [Laguna](engines/laguna/engine.patch) |
| [Qwen3.8 27B](models/qwen38-27b/) · 256K | **32.91** | [Gufo](engines/gufo/engine.patch) |
<!-- /models -->

[Single vs pair](RESULTS.md) · [Eight models on the C++ API](experiments/serving/) · [Qwen4 long answers](experiments/gufo-cover/long/) · [397B and MiniMax archive](ARCHIVE.md)

## C++/HIP tuning results

Both hosts generated one 320-token answer at a time. This chart compares pooled decode rates in isolated tests. The model table above shows serving API medians.

<a href="experiments/read-ahead/">
  <picture>
    <source media="(max-width: 600px)" srcset="assets/read-ahead-small-v0e86fc45d730.svg">
    <img alt="Two engine profiles on the same pair of systems." src="assets/read-ahead-v6c2d894f11cf.svg">
  </picture>
</a>

<!-- read-ahead -->
**Qwen4 35B Uncensored** gained **+7.62%** on short answers. With the build and stride held fixed, the switch from a fixed to an adaptive read limit gave **+2.82%**. The overall gain on **Qwen4 A3B** was **+3.26%**.

On [twelve other prompts](experiments/read-ahead/#transfer-to-other-prompts) after a fresh load and warm-up, Uncensored gained **+1.89%** and A3B gained **+1.15%**. When the forward pass followed a longer workload, A3B scored **−0.42%**.

**Flash Next Q4** gained **+2.87%** over its original profile. With the same weight reads, [choosing the draft length](experiments/read-ahead/price/#both-orders-on-flash-next-q4) added **+0.94%**. It slowed down Q2 and both Qwen4 models.

[Full study](experiments/read-ahead/) · 153 runs, 1802 responses · [Patches and commands](experiments/read-ahead/METHOD.md) · [Data](experiments/read-ahead/summary.json)
<!-- /read-ahead -->

## DeepSeek V4.1 Flash 1214

<a href="models/deepseek-v41-flash/">
  <picture>
    <source media="(max-width: 600px)" srcset="assets/deepseek-1214-small-v782b79395228.svg">
    <img alt="DeepSeek at 1M. Code and prose speeds, plus a separate test of the C++ loader." src="assets/deepseek-1214-v29dbaa6d9e58.svg">
  </picture>
</a>

<!-- deepseek -->
[Deployed API](models/deepseek-v41-flash/deployed.json) · **42.95 tok/s** median across 20 responses, with a 1M window, temperature zero and reasoning off. Median time to the first token was 249 ms.

Pooled throughput reached **60.79** tok/s on code, **39.38** on prose and **45.84** overall. The 50 tok/s threshold was reached by 8 of 8 code replies and 0 of 12 prose replies.
<!-- /deepseek -->

[Patches and measurements](experiments/deepseek-overlap/) · [Chat settings and first token](experiments/deepseek-overlap/SAMPLING.md) · [Long answers](experiments/deepseek-projections/) · [Routers](experiments/stream-languages/#router-pair)

The model [recovered three records in order](models/deepseek-v41-flash/retrieval.json) from 1,045,271 input tokens. It took **15 min 39 s** to start that answer. On a separate set of [eight JavaScript repairs](experiments/repair/), Off and Low each solved **7/8**. Max solved **5/8** at an 8,192-token limit.

[Original 1M baseline](models/deepseek-v41-flash/speed-1m.json) · [C++ loader](experiments/deepseek-load/) · [C++ router](native/router/) · [Reasoning levels](experiments/effort/)

## Reproduce a run

1. [Pick a recipe](MODELS.md) and [prepare the weights](docs/WEIGHTS.md). This repository distributes source changes and timings. You obtain weights separately.
2. [Build on both hosts](docs/BUILD.md) and [connect the ranks](docs/RUN.md). For a named C++/HIP profile, expand **Build and preview this profile** on the model page. It lists the patches in order and the exact launch flags.
3. [Measure the stream](native/#time-the-stream) using the C++ client. Compare results with [the published runs](RESULTS.md).

Verify the published results from the repository root with the [C++20 build dependencies](docs/BUILD.md#linux-prerequisites). The check runs without model weights.

```sh
b=native/build
cmake -S native -B "$b" \
  -G Ninja \
  -DCMAKE_BUILD_TYPE=Release
cmake --build "$b" -j4 \
  --target pages
"$b/pages" --check
```

## Measurement method

The table shows median decode speed across twenty 320-token responses, ten for Muse. [Ten prompts](bench/prompts.json) run at temperature zero with reasoning off. Decode time starts at the first event. A large context window describes capacity. [Near-limit measurements](RESULTS.md#long-context-and-quality) use separate requests.

[Engine changes](MODELS.md#engine-patches) · [Benchmarks](LAB.md) · [Client tools](native/) · [MIT](LICENSE) · [Upstream licenses](LICENSES/)
