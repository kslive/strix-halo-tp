![Strix Halo TP. Two MS-S1 MAX systems connected for a single token stream.](assets/strix-halo.svg)

<div align="center">

**[Results](#decode-speed)　·　[Model recipes](#what-changed-per-model)　·　[Build](#build-and-test)　·　[Launch](docs/RUN.md)　·　[Benchmarks](#measurement-method)　·　[Русский](README.ru.md)**

</div>

# Strix Halo TP

How much faster is a second Strix Halo when both machines generate the **same response**? We measured two 128 GB MS-S1 MAX systems over direct USB4 links. Each card below links the model, quantization, engine changes, process arguments and timings.

**Inside the engines**　[Qwen C++ / HIP](engines/gufo/engine.patch#L1225)　·　[GLM HIP](experiments/glm-q6/rows.patch#L19)　·　[Q8 HIP checks](experiments/q8-rows/check.cpp)　·　[RDMA C++](engines/gufo/rx4.patch)　·　[Stream test](experiments/stream-languages/)

C++ and HIP run the models. Rust manages the pair, routes requests and collects telemetry. [The live stream observer](native/events/) combines a C++ scanner with Rust. [Native CLI tools](native/) prepare selected builds and launch the two ranks. The original Python recipes remain available for reproducing historical measurements.

| Fastest fixed-length run | Largest measured gain | Largest model in this table |
| :-- | :-- | :-- |
| **121.67 tok/s** on [Qwen4 35B](models/qwen4-35b-a3b/) | **+72.20%** on [GLM-5.3 Flash](models/glm53-flash/) | **24.82 tok/s** on [Qwen3.5 397B](models/qwen35-397b-a17b/) |

## Decode speed

> **Archived experiments.** The 397B and MiniMax rows preserve measured runs. Neither configuration reached 30 tok/s across the mixed workload. Their patches, settings and results remain available for reproduction. The [BF16 router test](experiments/q397-router/) reached 25.78 tok/s median on 397B with all 55 control verdicts unchanged.

![Median single-stream speed on one and two machines, with each model’s measured gain.](assets/throughput.svg)

**Four of six** profiles with matched single-station measurements gained at least 25%. The two Qwen4 variants each lost two standard exact-match checks on the pair. The 397B, Flash Next Q4 and MiniMax rows have no matched single-system result.

<details>
<summary><strong>Numbers and time to first token</strong></summary>

| Model | Quant | Window | One | Two | Gain | Pair TTFT |
| :-- | :-- | --: | --: | --: | --: | --: |
| [Qwen4-35B-A3B](models/qwen4-35b-a3b/) | UD-Q4_K_XL | 1M | 101.32 | **121.67** | +20.09% | 67 ms |
| [Qwen4-35B-A3B Uncensored](models/qwen4-35b-a3b-uncensored/) | UD-Q4_K_XL | 1M | 104.66 | **120.29** | +14.94% | 65 ms |
| [Qwen3.8 Flash Next](models/qwen38-flash-next-q2/) | GSQ-RCO Q2_0 | 256K | 65.87 | **90.06** | +36.72% | 186 ms |
| [Qwen3.8 Flash Next](models/qwen38-flash-next-q4/) | UD-Q4_K_XL | 256K | — | **74.62** | — | 182 ms |
| [Muse Glimmer 1.5 30B](models/muse-glimmer-15-30b/) | INT4 | 1M | 31.33 | **39.32** | +25.48% | 354 ms |
| [GLM-5.3 Flash](models/glm53-flash/) | AJ-IQ2_XXS | 1M | 20.34 | **35.02** | +72.20% | 661 ms |
| [Qwen3.8-27B](models/qwen38-27b/) | UD-Q4_K_XL | 256K | 26.14 | **32.91** | +25.89% | 327 ms |
| [Qwen3.5-397B-A17B](models/qwen35-397b-a17b/) | UD-IQ4_XS | 256K | — | **24.82** | — | 833 ms |
| [MiniMax M3.1 Flash · pilot](models/minimax-m31-flash/) | UD-IQ3_S | 1,000,000 | — | **16.96** | — | 1,341 ms |

</details>

### DeepSeek V4.1 Flash 1214

[![Code and prose rates on two GPUs, with a separate comparison of startup times](assets/deepseek-1214.svg)](models/deepseek-v41-flash/)

[DeepSeek 1214](models/deepseek-v41-flash/) reached **57.75 tok/s on code**, **35.12 on prose** and **41.65 overall** across twenty 320-token responses. Median speed was 38.98 tok/s. All runs used both stations. A [C++ loader change](experiments/deepseek-load/) cut mean startup from 158.80 to 67.70 s. [Raw timings](models/deepseek-v41-flash/speed.json) · [Rust reproduction tools](native/) · [Both ranks](models/deepseek-v41-flash/preset.json)

**[1M context](models/deepseek-v41-flash/speed-1m.json)** · **58.11 tok/s** on code, **34.90** on prose, **41.54** pooled. The same 20 short answers matched the 131K run. A separate [1,045,271-token retrieval test](models/deepseek-v41-flash/retrieval.json) recovered 3/3 records in order. It took **15 min 39 s** to start the answer.

**How often did the code run?** [Eight repair tasks](experiments/repair/) gave Off and Low the same score of **7/8 functions** and **48/49 checks**. Off took 46.91 seconds for the set. Low took 311.83 seconds and failed a different check. Max finished five repairs at 8,192 tokens.

[![DeepSeek repair results by task and reasoning level](assets/repair.svg)](experiments/repair/)

[Stream benchmark in Rust](native/src/bin/measure.rs) · [21 replayable requests](native/requests.jsonl) · [Paired client for macOS](native/macos/)

### Which draft was faster for MiniMax?

The main table uses the [latest DSpark repeat](models/minimax-m31-flash/) at **16.96 tok/s**. The first run below measured **16.82** with the same settings. The 20 timed responses matched across runs.[See which weights contribute to each step](models/minimax-m31-flash/#why-decode-is-still-expensive).

**DSpark won 19 of 20** on the same pair. Median speed went from **14.93 to 16.82 tok/s**. Combined APU energy went from **14.39 to 12.65 J/token**. Both configurations passed 10 of 24 strict questions at zero reasoning budget. [Compare each response and try either draft](models/minimax-m31-flash/#which-draft-to-use).

[**Switch off the draft and the result depends on the prompt.**](models/minimax-m31-flash/#does-drafting-actually-help) In a repeat against direct decoding, DSpark raised pooled speed from **16.28 to 20.75 tok/s** for code. On prose it fell from **16.24 to 15.69 tok/s**.

### Does the published code reproduce the 35B result?

[See how each station scores half the draft vocabulary.](models/qwen4-35b-a3b/#what-changed) The target model verifies the merged proposals.

[We rebuilt it and tested the pair with the public client.](models/qwen4-35b-a3b/#public-rebuild) Median **118.43 tok/s** against the initial 121.67. Pooled throughput was within **0.17%** and the same 48 checks passed or failed in both runs. The rebuild record includes all 75 numerical measurements.

### What changed on the 397B model?

Two builds on the **same pair** went from **22.37 to 24.82 tok/s (+10.95%)**. All 20 timed responses improved. The output digests and lengths matched for all 76 requests. [See the per-prompt comparison, source changes and the seven remaining standard-mode misses](models/qwen35-397b-a17b/#same-hardware-two-builds).

A separate [dense weight experiment](experiments/q397-dense/) changed 375 matrices. Pooled decode was **24.72 → 27.28 tok/s** with Q4_0. It was faster on 18/20 requests, with 0/20 identical outputs. Scores on the reasoning checks went from 24/24 to 22/24. The main table keeps the original weights.

The [router and draft comparison](experiments/q397-router/) tests BF16 router weights and a larger DFlash draft independently. With the original draft, BF16 gave **25.33 tok/s** pooled versus 24.72 for F32, with 24/24 reasoning checks passed. The router file preserves every weight value. Outputs matched on 2/20 timed prompts.

## What changed per model

The first link opens a model recipe. The middle column jumps to the implementation. Gains are end-to-end comparisons of the listed profiles. Several changes run together, so a percentage in the chart cannot be credited to one kernel.

| Model | Source | Changes in the measured path |
| :-- | :-- | :-- |
| [Qwen4-35B-A3B](models/qwen4-35b-a3b/#what-changed) | [RX4](engines/gufo/rx4.patch) + [Gufo · HIP](engines/gufo/engine.patch#L3306) | DFlash2 head split, narrow matmuls, DBlaze tool draft |
| [Qwen4-35B-A3B Uncensored](models/qwen4-35b-a3b-uncensored/#what-changed) | [Gufo · HIP](engines/gufo/engine.patch#L3306) | Paired DFlash2 verification, no tool-specific draft |
| [Qwen3.8 Flash Next Q2](models/qwen38-flash-next-q2/#what-changed) | [RX4](engines/gufo/rx4.patch) + [Gufo · HIP](engines/gufo/engine.patch#L5893) | Native Q2_0 routed experts and repacked auxiliary tensors |
| [Qwen3.8 Flash Next Q4](models/qwen38-flash-next-q4/#what-changed) | [RX4](engines/gufo/rx4.patch) + [Gufo · HIP](engines/gufo/engine.patch#L5697) | Overlapped decode and two-rank vocabulary screening |
| [Muse Glimmer 1.5 30B](models/muse-glimmer-15-30b/#what-changed) | [Gufo + Muse · HIP](engines/muse/engine.patch#L231) | Packed KV tiles, paired output head and prompt handling |
| [GLM-5.3 Flash](models/glm53-flash/#what-changed) | [Laguna · HIP](engines/laguna/engine.patch#L842) | Split expert routing, shared-branch overlap, custom Q4_K kernels |
| [Qwen3.8-27B](models/qwen38-27b/#what-changed) | [Gufo · HIP](engines/gufo/engine.patch#L635) | WMMA attention, transposed values and packed output projection |
| [Qwen3.5-397B-A17B](models/qwen35-397b-a17b/#what-changed) | [llama.cpp · Vulkan](engines/llama-qwen/engine.patch#L421) | Local expert reads, cached reductions, graph reuse and DFlash |
| [MiniMax M3.1 Flash · pilot](models/minimax-m31-flash/#what-changed) | [llama.cpp · Vulkan](engines/llama-minimax/engine.patch#L32) | Sharded attention heads, Q4_0 K/V and DSpark with two proposals |

## Inside the experiments

[![MiniMax M3.1 Flash. 10 to 24 exact answers on the same 24 prompts. Median first visible text moved from 1.53 to 2.78 seconds.](assets/minimax-budget.svg)](models/minimax-m31-flash/#reasoning-budget)

[MiniMax M3.1 Flash](models/minimax-m31-flash/#reasoning-budget) produced **16.82 tok/s** on 20 visible-only responses at zero reasoning budget. It missed all six code questions in a separate short test. A budget of 128 passed all six. [See the DSpark settings, source and trade-off](models/minimax-m31-flash/).

[MiniMax verification graphs](experiments/minimax-graphs/) · Reusing graphs raised pooled speed by **23.16%** at the same confidence cutoff. A fixed proposal limit of two still won the test.

[DeepSeek 1214 · selective weight loading](experiments/deepseek-load/) · Both ranks skipped the peer’s data on 46,080 expert ranges each. Startup reads fell from about 396 to 205 GB across the two hosts.

[Qwen4 verifier experiment](experiments/gufo-width/) · See why a faster median can still mean more time to generate all 6,400 tokens. The [Uncensored repeat](experiments/gufo-width/#uncensored-repeat) shrank the apparent gain from 1.58% to **0.13%**. Eight runs and the patch are included.

[397B DFlash graph reuse](experiments/dflash-graphs/) · We cut graph rebuilds from **773 to 95** across the same 1,251 decisions. The default fixed-length draft retains a higher median.

[397B dense kernels](experiments/q8-0/) · Unrolling two tiles cut time by 6.50% on a hot buffer. In a rotating bank of weights, that lead shrank to 0.60%.

[GLM draft length](experiments/glm-prefix/) · Six policies, two control runs and 160 measured responses. The fastest Python request reached **52.50 tok/s**. The first-pass winner reached **34.48 vs 34.29 tok/s** over both rounds and lost one thinking check. We kept the original policy.

[GLM dense Q6_K](experiments/glm-q6/) · Two HIP kernels saved a median of **9.12%** in isolation. The complete model went from **34.28 to 34.68 tok/s (+1.14%)** over two rounds. All 100 timed replies after the control matched it. [32-case heatmap](assets/glm-q6.svg)

[Qwen4 35B · GPU work distribution](experiments/gufo-cover/) · Using 20 reader blocks instead of 40 raised pooled throughput by **1.48%** across two rounds (124.33 → 126.17 tok/s). In a [separate Q8 test](experiments/q8-rows/), grouping projection rows gained 0.69% and won 10 of 20 requests.

[Qwen4 prefetch](experiments/gufo-prefetch/) · Six side-stream variants matched the control on 234 requests. The best pooled result was only 0.10% above the original.

[397B Vulkan experiments](experiments/iq3-s/) · Seven IQ3_S kernel variations passed the bitwise checks. The timing runs explain why the reference kernel stayed in use.

[Qwen4 35B · C++ and Rust in the RDMA loop](experiments/rdma-ready/) · Eleven runs, **220 matched responses**. C++ led once and Rust led once. The control remains deployed.

[![Qwen4 35B RDMA polling. The ordering changed on repeat.](assets/rdma-repeats.svg)](experiments/rdma-ready/)

### Client runtime test

[Reasoning effort on eight models](experiments/effort/) · Off through max, the underlying engine levels, exact-output checks and an OMP configuration snippet.

[![Runtime experiment across four models](assets/stream-languages.svg)](experiments/stream-languages/)

[Python, Rust and C++ on four running models](experiments/stream-languages/) · 80 matching replies. C++ saved **0.63–0.66 ms per complete answer** scanning event boundaries. No consistent decode gain across models.

## How the two systems cooperate

| | Gufo + ROCm | llama.cpp + Vulkan |
| :-- | :-- | :-- |
| **First machine** | Rank 0 owns the HTTP session and coordinates the draft | HTTP coordinator, local drafter and one Vulkan RPC device |
| **Second machine** | Rank 1 computes the peer shard | Second Vulkan RPC device with a local copy of the indexed experts |
| **Between them** | RDMA for tensor exchange, separate bootstrap and control | Authenticated setup and a dedicated transport for reductions |
| **What changes** | Division of projections, attention work or routed experts depends on the model | Identical tensor split, model-specific weight loading and graph execution |

The [USB4 driver patch](engines/donnerkeule/engine.patch#L38) uses the negotiated route to distinguish two direct cables sharing a controller UUID. The measured profiles select a device per operation. Two attached cables do not imply double bandwidth for every kernel.

## Long context and quality

The [MiniMax pilot](models/minimax-m31-flash/#reasoning-budget) uses a different output allowance and has no near-limit result yet. Its tests are reported separately.

The long-input column uses a separate run with 320 generated tokens. Quality comes from 24 synthetic checks in each of two modes on short prompts. Click a model for per-run results and raw timings.

| Pair | Input tokens | Long tok/s | Standard | Thinking |
| :-- | --: | --: | --: | --: |
| [Qwen4-35B-A3B](models/qwen4-35b-a3b/) · UD-Q4_K_XL | 1,045,294 | 89.58 | 6/24 | 21/24 |
| [Qwen4-35B-A3B Uncensored](models/qwen4-35b-a3b-uncensored/) · UD-Q4_K_XL | 1,045,294 | 84.55 | 8/24 | 22/24 |
| [Qwen3.8 Flash Next](models/qwen38-flash-next-q2/) · GSQ-RCO Q2_0 | 260,842 | 72.94 | 11/24 | 24/24 |
| [Qwen3.8 Flash Next](models/qwen38-flash-next-q4/) · UD-Q4_K_XL | 260,842 | 70.02 | 15/24 | 23/24 |
| [Muse Glimmer 1.5 30B](models/muse-glimmer-15-30b/) · INT4 | 1,045,426 | 12.12 | 11/24 | 24/24 |
| [GLM-5.3 Flash](models/glm53-flash/) · AJ-IQ2_XXS | 1,045,294 | 15.84 | 11/24 | 21/24 |
| [Qwen3.8-27B](models/qwen38-27b/) · UD-Q4_K_XL | 260,842 | 16.72 | 11/24 | 24/24 |
| [Qwen3.5-397B-A17B](models/qwen35-397b-a17b/) · UD-IQ4_XS | 260,842 | 11.94 | 17/24 | 24/24 |

## Engine patches

The [source lock](engines/lock.json) pins six base patches and the four-window Gufo overlay by upstream commit and SHA-256 digest. The setup tool fetches the source, checks the revision, and verifies that the diff applies and can be reversed. Use a fresh directory for each run.

```sh
python3 tools/prepare.py gufo gufo-rx4 muse laguna
python3 tools/prepare.py llama-qwen llama-minimax
# Optional source only. This does not install a kernel module.
python3 tools/prepare.py donnerkeule
```

| Component | Purpose |
| :-- | :-- |
| [Gufo](engines/gufo/) | HIP kernels, tensor sharding, draft verification, distributed reductions |
| [Gufo RX4](engines/gufo/rx4.patch) | An extra receive window for both Flash Next profiles and Qwen4 35B with DBlaze. Use matching binaries on the two ranks. |
| [Muse](engines/muse/) | Glimmer extension, packed text attention, paired vocabulary projection |
| [Laguna](engines/laguna/) | GLM-5.3 Flash sharding, custom link and batched quantized matrix operations |
| [llama.cpp for Qwen](engines/llama-qwen/) | Vulkan, RPC communication, local expert loading and DFlash |
| [llama.cpp for MiniMax](engines/llama-minimax/) | Experimental tensor split, key cache, query tiling and DSpark support |
| [Strix HIP and Trellis](engines/strix/) | Separate EXL3 build for MiniMax, loopback transport setup and dual-node link measurements |
| [Donnerkeule](engines/donnerkeule/) | Two direct USB4 links sharing a controller, with symmetric routes |

The two llama.cpp patches target separate checkouts. The kernel patch is hardware-specific. Use isolated, trusted hosts and keep the HTTP and RPC endpoints private.

## Build and test

On each Linux host, [build the matching engine](docs/BUILD.md), [prepare its weights](docs/WEIGHTS.md) and [start the ranks](docs/RUN.md). To build the Qwen Vulkan branch after preparing it above, or to check the published numbers without GPUs, use the commands below.

```sh
# Build the selected engine
bash tools/build.sh llama-qwen

# Recompute the table locally with Python 3.11+
python3 bench/report.py --check
python3 bench/test_stream.py
python3 bench/spotcheck.py
python3 tools/test_tools.py
python3 models/minimax-m31-flash/report.py
python3 experiments/gufo-width/report.py
python3 experiments/iq3-s/report.py
python3 experiments/q8-0/report.py
python3 experiments/q397-dense/report.py
python3 experiments/q397-router/report.py
python3 experiments/glm-prefix/report.py
python3 experiments/glm-q6/kernels.py
python3 experiments/glm-q6/report.py
python3 experiments/gufo-prefetch/report.py
python3 experiments/gufo-cover/report.py
python3 experiments/stream-languages/report.py
python3 experiments/q8-rows/kernels.py
python3 experiments/q8-rows/report.py
python3 experiments/dflash-graphs/report.py
python3 experiments/minimax-graphs/report.py
python3 models/qwen4-35b-a3b/rebuild.py
```

With a compatible server on loopback, send a sequential speed run. The client also supports `--suite smoke` and `--suite quality`. The output file must be new.

```sh
python3 bench/stream.py --model qwen4-35b-a3b --family qwen --port 8080 --out run.jsonl
```

## Measurement method

- One warm-up, then [ten fixed prompts](bench/prompts.json) in forward and reverse order. Muse used one reverse pass. Each timed request generated 320 tokens at temperature zero. First-token latency (TTFT) is measured separately.
- Decode rate is `(tokens - 1) / (last event - first event)`. The main table uses the median over requests. Pooled rate divides the sum of token intervals by the sum of decode times.
- All fixed-length streams in this table contained visible output and zero reasoning characters. These are decode measurements with a length cap. They do not measure task completion.
- [Exact-match tests](bench/spotcheck.py) check arithmetic, code reading and structured output. Standard allows 112 tokens, thinking allows 1,024. Strict grading rejects extra text or truncation. These checks are a small regression suite.
- 256K means 262,144 tokens. 1M means 1,048,576. The pair uses two direct USB4 connections and a separate network interface. Each engine has its own communication path.

## Licenses

The [Strix](LICENSES/strix/) and [Trellis](LICENSES/strix-trellis/) changes use Apache-2.0. Original tools and documentation use [MIT](LICENSE). Upstream copyright and license texts are preserved in [LICENSES](LICENSES/). The separate Donnerkeule kernel patch is [GPL-2.0-only](LICENSES/driver/LICENSE). Model weights and runtime credentials are excluded. Check each model publisher’s terms before obtaining weights.
