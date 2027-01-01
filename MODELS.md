# Model recipes

**[Русский](MODELS.ru.md) · [Home](README.md) · [Setup](docs/README.md) · [C++ & HIP](PATCHES.md) · [Results](RESULTS.md) · [Experiments](LAB.md) · [Archive](ARCHIVE.md)**

[Two-station memory](#deepseek-memory-on-two-stations) · [Build](docs/BUILD.md) · [Weights](docs/WEIGHTS.md) · [Launch](docs/RUN.md) · [Native client](native/) · [Engine revisions](engines/lock.json)

## Builds and results

Start with the model page for its weight manifest and launch flags. The API column reports the median of the [320-token reference test](RESULTS.md). The final column links to a separate tuning test on the pair, usually read-ahead. For DeepSeek it links to repeated edits. See [the full patch comparison](PATCHES.md#patch-order-by-model) for the combined software effect.

<!-- model-index -->
| Model · window | API, tok/s | Serving settings | Controlled test |
| :-- | --: | :-- | :-- |
| [Qwen4 35B Uncensored](models/qwen4-35b-a3b-uncensored/) · 1M | **128.16** | [`size3`](models/qwen4-35b-a3b-uncensored/#matched-engine-tests) | [`size3` · +7.62%](models/qwen4-35b-a3b-uncensored/#matched-engine-tests) |
| [Qwen4 35B A3B](models/qwen4-35b-a3b/) · 1M | **123.84** | [`line8`](models/qwen4-35b-a3b/#matched-engine-tests) | [`line8` · +3.26%](models/qwen4-35b-a3b/#matched-engine-tests) |
| [Qwen3.8 Flash Next Q2](models/qwen38-flash-next-q2/) · 256K | **93.04** | [`line6`](models/qwen38-flash-next-q2/#matched-engine-tests) | [`line6` · +1.73%](models/qwen38-flash-next-q2/#matched-engine-tests) |
| [Qwen3.8 Flash Next Q4](models/qwen38-flash-next-q4/) · 256K | **76.98** | [`width-fixed`](models/qwen38-flash-next-q4/#matched-engine-tests) | [`width-fixed` · +2.87%](models/qwen38-flash-next-q4/#matched-engine-tests) |
| [Muse Glimmer 1.5 30B](models/muse-glimmer-15-30b/) · 1M | **43.81** | [`stride-draft`](models/muse-glimmer-15-30b/#matched-engine-tests) | [`stride-draft` · +1.15%](models/muse-glimmer-15-30b/#matched-engine-tests) |
| [DeepSeek V4.1 Flash](models/deepseek-v41-flash/) · 1M | **42.68** | [DSpark](models/deepseek-v41-flash/#run-it) | [Repeated edits](experiments/repeated-edits/README.md) |
| [GLM-5.3 Flash](models/glm53-flash/) · 1M | **35.64** | [`read8`](models/glm53-flash/#matched-engine-tests) | [`read8` · +0.88%](models/glm53-flash/#matched-engine-tests) |
| [Qwen3.8 27B](models/qwen38-27b/) · 256K | **33.86** | [`both-full`](models/qwen38-27b/#matched-engine-tests) | [`both-full` · +1.53%](models/qwen38-27b/#matched-engine-tests) |
<!-- /model-index -->

[Start with Qwen4](docs/README.md) · [Per-model patch order](PATCHES.md) · [GLM-5.4, Qwen3.5 397B and MiniMax](ARCHIVE.md)

## DeepSeek memory on two stations

Keeping the same files on both SSDs lets the stations read in parallel. Each GPU stores and computes on its own slice of the expert matrices. [During loading](experiments/paired-load/), the first station also reads some of its peer’s data and sends it over RDMA.

<!-- device-memory -->
Each SSD has **317.29 GiB** for the [seven model files, draft and optional projector](models/deepseek-v41-flash/weights.json). The last shard holds the **125.89 GiB** Engram table. Gufo reads rows on demand.

| GPU · GiB | HIP capacity | Branch cache off | 1 GiB limit |
| :-- | --: | --: | --: |
| A · rank 0 | 122.00 | 107.03 | **107.92** |
| B · rank 1 | 122.00 | 102.74 | **103.62** |
<!-- /device-memory -->

Each GPU has its own HIP limit. The last two columns show device-wide use at the end of loading, including weights, the draft and buffers. Running the two configurations in reverse order gave the same readings. Usage can change as the context fills.

[HIP readings](models/deepseek-v41-flash/memory.json) · [Branch cache results](experiments/dialogue/README.md#return-to-a-branch-with-1-gib) · [C++ calculation](models/deepseek-v41-flash/memory.hpp)

## Base engine changes

| Model | Source | Changes in the measured path |
| :-- | :-- | :-- |
| [Qwen4-35B-A3B](models/qwen4-35b-a3b/#what-changed) | [RX4](engines/gufo/rx4.patch) + [Gufo · HIP](engines/gufo/engine.patch#L3306) | DFlash2 head split, narrow matmuls, DBlaze tool draft |
| [Qwen4-35B-A3B Uncensored](models/qwen4-35b-a3b-uncensored/#what-changed) | [Gufo · HIP](engines/gufo/engine.patch#L3306) | Paired DFlash2 verification in the base preset |
| [Qwen3.8 Flash Next Q2](models/qwen38-flash-next-q2/#what-changed) | [RX4](engines/gufo/rx4.patch) + [Gufo · HIP](engines/gufo/engine.patch#L5893) | Native Q2_0 routed experts and repacked auxiliary tensors |
| [Qwen3.8 Flash Next Q4](models/qwen38-flash-next-q4/#what-changed) | [RX4](engines/gufo/rx4.patch) + [Gufo · HIP](engines/gufo/engine.patch#L5697) | Overlapped decode and two-rank vocabulary screening |
| [Muse Glimmer 1.5 30B](models/muse-glimmer-15-30b/#what-changed) | [Gufo + Muse · HIP](engines/muse/engine.patch#L231) | Packed KV tiles, paired output head and prompt handling |
| [DeepSeek V4.1 Flash 1214](models/deepseek-v41-flash/) | [RX4](engines/gufo/rx4.patch) + [C++ loader](experiments/deepseek-load/) + [DSpark](experiments/deepseek-overlap/) | The hosts [share some SSD reads](experiments/paired-load/). In greedy decoding the target model verifies [field predictions](experiments/field-transfer/) and [edits](experiments/repeated-edits/) learned earlier in the response. |
| [GLM-5.3 Flash](models/glm53-flash/#what-changed) | [Laguna · HIP](engines/laguna/engine.patch#L842) | Split expert routing, shared-branch overlap, custom Q4_K kernels |
| [Qwen3.8-27B](models/qwen38-27b/#what-changed) | [Gufo · HIP](engines/gufo/engine.patch#L635) | WMMA attention, transposed values and packed output projection |

## Rebuild on the pair

[See how each station scores half the draft vocabulary.](models/qwen4-35b-a3b/#what-changed) The target model verifies the merged proposals.

[We rebuilt it and tested the pair with the public client.](models/qwen4-35b-a3b/#public-rebuild) Median **118.43 tok/s** against the initial 121.67. Pooled throughput was within **0.17%** and the same 48 checks passed or failed in both runs. The rebuild record includes all 75 numerical measurements.

## How the two systems cooperate

| | Gufo + ROCm | llama.cpp + Vulkan |
| :-- | :-- | :-- |
| **First machine** | Rank 0 owns the HTTP session and coordinates the draft | HTTP coordinator, local drafter and one Vulkan RPC device |
| **Second machine** | Rank 1 computes the peer shard | Second Vulkan RPC device with a local copy of the indexed experts |
| **Between them** | RDMA for tensor exchange, separate bootstrap and control | Authenticated setup and a dedicated transport for reductions |
| **What changes** | Division of projections, attention work or routed experts depends on the model | Identical tensor split, model-specific weight loading and graph execution |

The [USB4 driver patch](engines/donnerkeule/engine.patch#L38) uses the negotiated route to distinguish two direct cables sharing a controller UUID. The measured profiles select a device per operation. Two attached cables do not imply double bandwidth for every kernel.

## Engine patches

Use [named profiles](PATCHES.md) for the measured builds. This example prepares the base engine for a control run.

The [source lock](engines/lock.json) pins the base patches and the four-window Gufo overlay by upstream commit and SHA-256 digest. The setup tool fetches the source, checks the revision, and verifies that the diff applies and can be reversed. Use a fresh directory for each run.

~~~sh
cmake -S native -B native/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build native/build --parallel 4 --target prepare
native/build/prepare --out work/example gufo-rx4 muse
~~~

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

## Licensing

The [Strix](LICENSES/strix/) and [Trellis](LICENSES/strix-trellis/) changes use Apache-2.0. Original tools and documentation use [MIT](LICENSE). Upstream copyright and license texts are preserved in [LICENSES](LICENSES/). The separate Donnerkeule kernel patch is [GPL-2.0-only](LICENSES/driver/LICENSE). Model weights and runtime credentials are excluded. Check each model publisher’s terms before obtaining weights.
