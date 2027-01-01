![Strix Halo TP. Two MS-S1 MAX computers sharing one generation.](assets/strix-halo-vbbb0dd61bfc1.svg)

<div align="center">

**[Русский](README.ru.md) · [Setup](docs/README.md) · [Models](MODELS.md) · [C++ & HIP](PATCHES.md) · [Results](RESULTS.md) · [Experiments](LAB.md)**

</div>

# One reply, two GPUs

Two **MS-S1 MAX** stations generate one reply over USB4. Each has a Radeon 8060S and [128 GB of unified memory](MODELS.md#deepseek-memory-on-two-stations). Compare [one station with two](#models) and [the effect of the C++ and HIP patches](#what-the-patches-changed) across eight configurations.

## Models

<!-- station-speed -->
Largest relative gain · **GLM-5.3 Flash** 20.34 → **35.64 tok/s** (+75.26%).
<!-- /station-speed -->

Orange shows the earlier single-station runs. Teal shows the tuned pair, including software changes. DeepSeek has no comparable single-station result.

<a href="RESULTS.md">
<picture>
  <source media="(max-width: 600px)" srcset="assets/station-speed-small-v21980018291e.svg">
  <img src="assets/station-speed-v596410bc061d.svg" alt="API median for 320-token replies on one host and on the tuned pair. DeepSeek has only a paired result." width="100%">
</picture>
</a>

[All rates and latency](RESULTS.md) · [Weights and contexts](MODELS.md) · [Repeat the API test](experiments/verified-drafts/api/README.md#repeat-the-chart-test)

## What the patches changed

<!-- patch-speed -->
**28 min 54 s → 25 min 02 s across 448 requests per build** (-13.41%). All 448 output pairs matched. Both builds passed 359 checks.
<!-- /patch-speed -->

Both builds used the **same two GPUs**, weights, quantization and settings. The second build adds the standard profile patches starting with verified drafts. Bars show engine decode speed. Total time includes prompt processing and delivery.

<a href="experiments/engine-pairs/README.md">
<picture>
  <source media="(max-width: 600px)" srcset="assets/patch-speed-small-v16e3a052a97c.svg">
  <img src="assets/patch-speed-v743f79a3cc2a.svg" alt="Engine decode speed before and after the C++ and HIP patches. Same two GPUs, weights and settings. Each model ran 56 requests per build." width="100%">
</picture>
</a>

<!-- response-cost -->
Total time by task · Tool calls **-47.34%**, data and edits **-17.53%**, free-form text and code **-0.18%**.
<!-- /response-cost -->

<!-- branch-summary -->
[Resuming a conversation](experiments/dialogue/README.md#branch-latency) · Qwen3.8 Flash Next with C++ patches and 2 GiB of cache per GPU displayed the first text sooner. Median across 27 returns · Q2 **3231 → 184 ms**, Q4 **3253 → 196 ms**.
<!-- /branch-summary -->

The workloads and timers differ between charts. Compare percentages within each chart.

[Per-model gains and uncertainty](experiments/engine-pairs/README.md) · [Time by task](PATCHES.md#time-by-task) · [Source and patch order](PATCHES.md)

## Run it

1. [Set up both hosts](docs/README.md) and [choose a profile](MODELS.md).
2. [Build the tools](docs/BUILD.md), [check the weights](docs/WEIGHTS.md) and [start the pair](docs/RUN.md).
3. [Reproduce a comparison](experiments/engine-pairs/README.md) or [explore individual optimizations](LAB.md).

[Archived profiles](ARCHIVE.md) · [License](LICENSE) · [Third-party notices](LICENSES/)
