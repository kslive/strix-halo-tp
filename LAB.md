# Experiment index

**[Русский](LAB.ru.md) · [Home](README.md) · [Setup](docs/README.md) · [Models](MODELS.md) · [C++ & HIP](PATCHES.md) · [Results](RESULTS.md) · [Archive](ARCHIVE.md)**

Use [results](RESULTS.md) for the current API and [the patch map](PATCHES.md) for the exact changes in each build. This index also includes earlier controls, unsuccessful variants and tests of individual kernels. Rates from different workloads cannot be added together.

[Benchmarks](#benchmarks) · [Draft verification](#draft-verification) · [Loading and communication](#loading-and-communication) · [DeepSeek](#deepseek) · [Qwen4 and Qwen3.8](#qwen4-and-qwen38) · [GLM-5.3 Flash](#glm-53-flash) · [Retired profiles](#retired-profiles)

## Benchmarks

- [Full patch set on the same pair](experiments/engine-pairs/README.md)
- [Current API test with 320 tokens per answer](experiments/verified-drafts/api/README.md)
- [First visible text when switching conversation branches](experiments/dialogue/README.md)
- [Earlier API benchmark across eight models](experiments/serving/README.md)
- [How much the C++, Rust and Python stream readers cost](experiments/stream-languages/README.md)
- [Reasoning settings by engine](experiments/effort/README.md)

## Draft verification

- [Models checking proposed tokens for tool calls and edits](experiments/verified-drafts/README.md)
- [Predicting values from earlier fields](experiments/field-transfer/README.md)
- [Tracking repeated edits in source code](experiments/edit-cursor/README.md)
- [Reusing rows with sampling enabled](experiments/sampled-rows/README.md)

## Loading and communication

- [Reading only the expert rows assigned to each rank](experiments/fast-start/README.md)
- [Parallel expert reads on Flash Next Q2](experiments/paired-rows/README.md)
- [Which SSD reads each part of the Qwen weights](experiments/paired-rows/mixed.md)
- [Fetching weights while the other GPU sends data](experiments/read-ahead/README.md)
- [Reproducing the read-ahead comparison](experiments/read-ahead/METHOD.md)
- [One USB4 rail, small and large RDMA messages](experiments/strix-control/README.md)
- [C++ and Rust polling the receive queue](experiments/rdma-ready/README.md)

<details>
<summary>RDMA time saved at each message size</summary>

[![RDMA time saved at each message size](assets/strix-rdma-v469555e5a629.svg)](experiments/strix-control/README.md)

</details>

## DeepSeek

<!-- current-api -->
[Reference API test](models/deepseek-v41-flash/) · **42.68 tok/s** median over 20 answers. [GPU transfers](experiments/deepseek-overlap/) · [Sampling and first-token latency](experiments/deepseek-overlap/SAMPLING.md).
<!-- /current-api -->

- [Predicting the next edit and checking it against the model](experiments/repeated-edits/README.md)
- [Overlapping transfers with model execution](experiments/block-schedule/README.md)
- [Sharing SSD reads across the pair](experiments/paired-load/README.md)
- [Skipping the other rank’s rows](experiments/deepseek-load/README.md)
- [Transferring parts of the feed-forward block](experiments/deepseek-overlap/README.md)
- [Sampling and time to first token](experiments/deepseek-overlap/SAMPLING.md)
- [Fetching weights for the shared down projection](experiments/deepseek-overlap/mid/README.md)
- [Breaking up the vocabulary projection](experiments/deepseek-overlap/vocab/README.md)
- [Split transfers and read-ahead together](experiments/deepseek-overlap/combined/README.md)
- [Draft width and long answers](experiments/deepseek-projections/README.md)
- [Reading sign bits on the Radeon 8060S](experiments/deepseek-projections/signs/README.md)
- [Choosing a kernel by layer](experiments/deepseek-projections/signs/dispatch/README.md)
- [IQ3_XXS lookup cost](experiments/deepseek-projections/signs/iq3/README.md)
- [Initial API rates and GPU profile](experiments/deepseek-pair/README.md)
- [Eight programming tasks with hidden tests](experiments/repair/README.md)

## Qwen4 and Qwen3.8

- [How many DFlash2 tokens to check at once](experiments/gufo-width/README.md)
- [GPU blocks waiting for the peer](experiments/gufo-cover/README.md)
- [Answers up to 2,048 tokens](experiments/gufo-cover/long/README.md)
- [Reading weights on a side stream](experiments/gufo-prefetch/README.md)
- [Grouping Q8 projection rows](experiments/q8-rows/README.md)
- [Choosing which Gufo weights to read in advance](experiments/read-ahead/gufo/README.md)
- [Read limits for Flash Next](experiments/read-ahead/payload/README.md)
- [DFlash verification cost on the pair](experiments/read-ahead/price/README.md)
- [Weight transfers in Qwen3.8 27B](experiments/read-ahead/dense/README.md)
- [Qwen3.8 27B kernel schedules](experiments/read-ahead/sliced/README.md)
- [Q5_K timings by matrix shape](experiments/read-ahead/sliced/RESULTS.md)
- [IQ4_XS timings by matrix shape](experiments/read-ahead/sliced/IQ4.md)

## GLM-5.3 Flash

- [Reading large tensors once](experiments/striped-load/README.md)
- [Splitting the last block of the prompt](experiments/prompt-partition/README.md)
- [Q6_K kernels in isolation and in the full model](experiments/glm-q6/README.md)
- [Draft length, speed and reasoning checks](experiments/glm-prefix/README.md)
- [Read-ahead in Laguna](experiments/read-ahead/laguna/README.md)

## Retired profiles

[Reference configurations and limitations](ARCHIVE.md)

- [GLM-5.4 · parallel upload and API timings](experiments/paired-upload/README.md)
- [GLM-5.4 · sparse expert tiles](experiments/expert-tiles/README.md)
- [GLM-5.4 · code with repeated sections](experiments/verified-edits/README.md)
- [GLM-5.4 · structured records](experiments/record-drafts/README.md)
- [GLM-5.4 · reusing history](experiments/loop-history/README.md)
- [GLM-5.4 · masked attention checks](experiments/hidden-kv/README.md)
- [GLM · repetition and tool errors across versions](experiments/decoding-loops/README.md)
- [397B · dense projection precision](experiments/q397-dense/README.md)
- [397B · routing and DFlash](experiments/q397-router/README.md)
- [397B · caching computation graphs](experiments/dflash-graphs/README.md)
- [397B · Q8_0 dense kernels](experiments/q8-0/README.md)
- [397B · IQ3_S expert projections](experiments/iq3-s/README.md)
- [MiniMax · computation graphs by draft length](experiments/minimax-graphs/README.md)

[Sensor method](bench/SENSORS.md) · [Native tools](native/) · [Engine revisions](engines/lock.json)
