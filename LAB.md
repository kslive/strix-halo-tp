# Experiments

[Overview](README.md) · [Recipes](MODELS.md) · [Results](RESULTS.md) · [Experiments](LAB.md) · [Archive](ARCHIVE.md) · [Русский](LAB.ru.md)

## Verified drafts on two GPUs

[C++ patches, measurements and reproduction](experiments/verified-drafts/)

## Reading weights during GPU transfers

[Compare profiles](experiments/read-ahead/) · [Patches and launch commands](experiments/read-ahead/METHOD.md) · [Per-response timings](experiments/read-ahead/runs.json)

## DeepSeek

[Repeated edits](experiments/repeated-edits/) · [C++ predictor](experiments/repeated-edits/rewrite.hpp) · [85 pairs](experiments/repeated-edits/deepseek.json) · [56 engine timings](experiments/repeated-edits/results/deepseek.json)

Earlier tests isolate [field prediction](experiments/field-transfer/), [shared weight reads](experiments/paired-load/) and [transfer scheduling](experiments/block-schedule/).

<!-- current-api -->
[Current API](models/deepseek-v41-flash/) · **42.68 tok/s** median over 20 answers. [GPU transfers](experiments/deepseek-overlap/) · [Sampling and first-token latency](experiments/deepseek-overlap/SAMPLING.md).
<!-- /current-api -->

[Long answers and kernel tests](experiments/deepseek-projections/) · Changing draft width raised pooled throughput from **44.88 to 45.72 tok/s** on 24 pairs of 1,024-token answers. Every pair matched.

[Baseline API and GPU profile](experiments/deepseek-pair/) · **39.54 tok/s** median and 131 verification cycles per GPU.

[![Eight code repairs on the paired model](assets/repair.svg)](experiments/repair/)

[Code repair](experiments/repair/) · The model was given a broken JavaScript function and a contract. We kept the tests hidden and scored 35 answers in isolated WebAssembly runtimes.

[DeepSeek 1214 · selective weight loading](experiments/deepseek-load/) · Both ranks skipped the peer’s data on 46,080 expert ranges each. Startup reads fell from about 396 to 205 GB across the two hosts.

## Qwen4 35B

[![Qwen4 35B RDMA polling. The ordering changed on repeat.](assets/rdma-repeats.svg)](experiments/rdma-ready/)

[Qwen4 35B · C++ and Rust in the RDMA loop](experiments/rdma-ready/) · Eleven runs, **220 matched responses**. C++ led once and Rust led once. The control remains deployed.

[Qwen4 verifier experiment](experiments/gufo-width/) · See why a faster median can still mean more time to generate all 6,400 tokens. The [Uncensored repeat](experiments/gufo-width/#uncensored-repeat) shrank the apparent gain from 1.58% to **0.13%**. Eight runs and the patch are included.

[Qwen4 35B · GPU work distribution](experiments/gufo-cover/) · Using 20 reader blocks instead of 40 raised pooled throughput by **1.48%** across two rounds (124.33 → 126.17 tok/s). In a [separate Q8 test](experiments/q8-rows/), grouping projection rows gained 0.69% and won 10 of 20 requests.

[Qwen4 35B · up to 2,048 output tokens](experiments/gufo-cover/long/) · Mode 4 changed pooled throughput by **+0.80%** on A3B and **+1.99%** on Uncensored against the same RX4 control. All 40 paired answers matched. Only Uncensored improved in both orders.

[Qwen4 prefetch](experiments/gufo-prefetch/) · Six side-stream variants matched the control on 234 requests. The best pooled result was only 0.10% above the original.

[Short follow-up](experiments/gufo-cover/long/#short-answers-and-correctness) · All 288 comparisons matched stock. The 320-token result varied by less than 1% in both variants.

## GLM-5.3 Flash

[GLM draft length](experiments/glm-prefix/) · Six policies, two control runs and 160 measured responses. The fastest Python request reached **52.50 tok/s**. The first-pass winner reached **34.48 vs 34.29 tok/s** over both rounds and lost one thinking check. We kept the original policy.

[GLM dense Q6_K](experiments/glm-q6/) · Two HIP kernels saved a median of **9.12%** in isolation. The complete model went from **34.28 to 34.68 tok/s (+1.14%)** over two rounds. All 100 timed replies after the control matched it. [32-case heatmap](assets/glm-q6.svg)

## GPU transfers

[![Median time saved by direct transfers](assets/strix-rdma-v469555e5a629.svg)](experiments/strix-control/)

[Strix control ring](experiments/strix-control/) · Direct RDMA reduced the median for 12 KiB by **30.09%**. At 96 KiB it took **17.75% longer**. The test covered one USB4 rail and 17,280 timed exchanges without a model.

## Client and reasoning settings

[Reasoning effort on eight models](experiments/effort/) · Off through max, the underlying engine levels, exact-output checks and an OMP configuration snippet.

[Eight models through the C++ API](experiments/serving/) · 150 answers, separate code and prose rates, and the number of replies above 50 tok/s. [Two routers, one loaded DeepSeek](experiments/stream-languages/#router-pair) isolates the effect of replacing the server.

[![Runtime experiment across four models](assets/stream-languages.svg)](experiments/stream-languages/)

[Python, Rust and C++ on four running models](experiments/stream-languages/) · 80 matching replies. C++ saved **0.63–0.66 ms per complete answer** scanning event boundaries. No consistent decode gain across models.

[DeepSeek C++ check](experiments/stream-languages/deepseek-cpp.json) · 16 of 16 responses matched. Median throughput was 44.48 tok/s for direct reads and 44.59 with the additional scanner. No clear decode gain.

## Reproduction

[Native launchers and stream reader](native/) · [Public build settings](MODELS.md) · [Method](RESULTS.md#method) · [Older 397B and MiniMax experiments](ARCHIVE.md)
