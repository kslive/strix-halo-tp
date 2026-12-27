![Strix Halo TP. Two MS-S1 MAX computers sharing one generation.](assets/strix-halo-vbbb0dd61bfc1.svg)

<div align="center">

**[Русский](README.ru.md) · [Models](MODELS.md) · [Build](docs/BUILD.md) · [Run](docs/RUN.md) · [Experiments](LAB.md)**

</div>

Two **128 GB MS-S1 MAX** systems generate one answer together. The engines split the work between two Radeon 8060S GPUs over direct USB4 links. Each result below measures one stream.

## Models

<a href="RESULTS.md">
  <picture>
    <source media="(max-width: 600px)" srcset="assets/throughput-small-v6516c1fb2e34.svg">
    <img alt="Median tokens per second on eight models, including DeepSeek V4.1 Flash at 1M context." src="assets/throughput-va8e4dafe6a3c.svg">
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
| [Muse Glimmer 1.5 30B](models/muse-glimmer-15-30b/) · 1M | **39.32** | [Muse](engines/muse/engine.patch) |
| [DeepSeek V4.1 Flash](models/deepseek-v41-flash/) · 1M | **38.35** | [DSpark](experiments/deepseek-load/) |
| [GLM-5.3 Flash](models/glm53-flash/) · 1M | **35.02** | [Laguna](engines/laguna/engine.patch) |
| [Qwen3.8 27B](models/qwen38-27b/) · 256K | **32.91** | [Gufo](engines/gufo/engine.patch) |
<!-- /models -->

[Single vs pair](RESULTS.md) · [Eight models on the C++ API](experiments/serving/) · [Qwen4 long answers](experiments/gufo-cover/long/) · [397B and MiniMax archive](ARCHIVE.md)

## DeepSeek V4.1 Flash 1214

<a href="models/deepseek-v41-flash/">
  <picture>
    <source media="(max-width: 600px)" srcset="assets/deepseek-1214-small-vaf71ddf24c89.svg">
    <img alt="DeepSeek at 1M. Code and prose speeds, plus a separate test of the C++ loader." src="assets/deepseek-1214-v0362c2512506.svg">
  </picture>
</a>

<!-- deepseek -->
At 1M context the median across 20 short answers was **38.35 tok/s**. Rates over total decode time were **58.11** on code, **34.90** on prose and **41.54 tok/s** overall. Median time to first token was 252 ms.

A [repeat through the local API](experiments/stream-languages/#deepseek-full) on the same prompts reached **39.87 tok/s** (+3.97% over the original median). Adding a C++ stream scanner gave **39.75 tok/s**. All 20 pairs matched.

A [router comparison](experiments/stream-languages/#router-pair) on the same running engine gave **39.55 tok/s** with Rust and **39.41 tok/s** with C++. C++ won 9 of 20 pairs. The test found no consistent decode gain from changing routers.
<!-- /deepseek -->

[Latest check](experiments/deepseek-pair/) · **39.54 tok/s** on the deployed API. Seven of eight code answers and zero of twelve prose answers reached 50 tok/s. [Long answers and kernel tests](experiments/deepseek-projections/).

The model [recovered three records in order](models/deepseek-v41-flash/retrieval.json) from 1,045,271 input tokens. It took **15 min 39 s** to start that answer. On a separate set of [eight JavaScript repairs](experiments/repair/), Off and Low each solved **7/8**. Max solved **5/8** at an 8,192-token limit.

[Raw 1M run](models/deepseek-v41-flash/speed-1m.json) · [C++ loader](experiments/deepseek-load/) · [C++ router](native/router/) · [Reasoning levels](experiments/effort/)

## Reproduce a run

1. [Pick a recipe](MODELS.md) and [prepare the weights](docs/WEIGHTS.md). This repository distributes source changes and timings. You obtain weights separately.
2. [Build the engine](docs/BUILD.md) on both hosts and [launch both ranks](docs/RUN.md).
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
