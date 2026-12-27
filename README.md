# Strix Halo TP

**Two Ryzen AI Max+ 395 systems decoding one response.** Per-model timings, source patches and tests for local inference on Radeon 8060S.

[Decode speed](#decode-speed) · [Long context and quality](#long-context-and-quality) · [Engine patches](#engine-patches) · [Method](#measurement-method) · [Licenses](#licenses)

## Decode speed

Median output tokens per second on 320-token responses, with one active sequence. The pair splits the model across two 128 GB MS-S1 MAX systems. All rates below come from individual streams.

| Model | Quant | Window | One | Two | Gain | Pair TTFT |
| :-- | :-- | --: | --: | --: | --: | --: |
| [Qwen4-35B-A3B](models/qwen4-35b-a3b/) | UD-Q4_K_XL | 1M | 101.32 | **121.67** | +20.09% | 67 ms |
| [Qwen4-35B-A3B Uncensored](models/qwen4-35b-a3b-uncensored/) | UD-Q4_K_XL | 1M | 104.66 | **120.29** | +14.94% | 65 ms |
| [Qwen3.8 Flash Next](models/qwen38-flash-next-q2/) | GSQ-RCO Q2_0 | 256K | 65.87 | **90.06** | +36.72% | 186 ms |
| [Qwen3.8 Flash Next](models/qwen38-flash-next-q4/) | UD-Q4_K_XL | 256K | — | **74.62** | — | 182 ms |
| [Muse Glimmer 1.5 30B](models/muse-glimmer-15-30b/) | INT4 | 1M | 31.33 | **39.32** | +25.48% | 354 ms |
| [GLM-5.3 Flash](models/glm53-flash/) | AJ-IQ2_XXS | 1M | 20.34 | **34.13** | +67.83% | 664 ms |
| [Qwen3.8-27B](models/qwen38-27b/) | UD-Q4_K_XL | 256K | 26.14 | **32.91** | +25.89% | 327 ms |
| [Qwen3.5-397B-A17B](models/qwen35-397b-a17b/) | UD-IQ4_XS | 256K | — | **24.82** | — | 833 ms |

**4 of 6** matched profiles gained at least 25%. GLM-5.3 Flash gained the most. A dash means no matched single-system result. The Qwen4 variants ran faster but each lost two checks in standard mode.

## Long context and quality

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

[Six independent patches](engines/lock.json) pin the exact upstream commits and SHA-256 digests. The setup tool fetches the source, checks the revision, and verifies that the diff applies and can be reversed. Use a fresh directory for each run.

```sh
python3 tools/prepare.py gufo muse laguna
python3 tools/prepare.py llama-qwen llama-minimax
# Optional source only. This does not install a kernel module.
python3 tools/prepare.py donnerkeule
```

| Component | Purpose |
| :-- | :-- |
| [Gufo](engines/gufo/) | HIP kernels, tensor sharding, draft verification, distributed reductions |
| [Muse](engines/muse/) | Glimmer extension, packed vision-free text path, paired vocabulary projection |
| [Laguna](engines/laguna/) | GLM-5.3 Flash sharding, custom link and batched quantized matrix operations |
| [llama.cpp for Qwen](engines/llama-qwen/) | Vulkan, RPC communication, local expert loading and DFlash |
| [llama.cpp for MiniMax](engines/llama-minimax/) | Experimental tensor split, key cache, query tiling and DSpark support |
| [Donnerkeule](engines/donnerkeule/) | Two direct USB4 links sharing a controller, with symmetric routes |

The two llama.cpp patches target separate checkouts. The kernel patch is hardware-specific. Use isolated, trusted hosts and keep the HTTP and RPC endpoints private.

## Measurement method

- One warm-up, then [ten fixed prompts](bench/prompts.json) in forward and reverse order. Muse used one reverse pass. Each timed request generated 320 tokens at temperature zero. First-token latency (TTFT) is measured separately.
- Decode rate is `(tokens - 1) / (last event - first event)`. The main table uses the median over requests. Pooled rate divides the sum of token intervals by the sum of decode times.
- All fixed-length streams in this table contained visible output and zero reasoning characters. These are decode measurements with a length cap. They do not measure task completion.
- [Exact-match tests](bench/spotcheck.py) check arithmetic, code reading and structured output. Standard allows 112 tokens, thinking allows 1,024. Strict grading rejects extra text or truncation. These checks are a small regression suite.
- 256K means 262,144 tokens. 1M means 1,048,576. The pair uses two direct USB4 connections and a separate network interface. Each engine has its own communication path.

## Licenses

Original tools and documentation use [MIT](LICENSE). Upstream copyright and license texts are preserved in [LICENSES](LICENSES/). The separate Donnerkeule kernel patch is [GPL-2.0-only](LICENSES/driver/LICENSE). Model weights and runtime credentials are excluded. Check each model publisher’s terms before obtaining weights.
