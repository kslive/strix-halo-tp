# Qwen3.5-397B-A17B · UD-IQ4_XS

**[Home](../../README.md) · [Models](../../MODELS.md) · [Archive](../../ARCHIVE.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md)**

<details>
<summary>On this page</summary>

- [Same hardware, two builds](#same-hardware-two-builds)
- [Experimental graph reuse](#experimental-graph-reuse)
- [What changed](#what-changed)
- [Measurement details](#measurement-details)
- [Experimental Vulkan kernels](#experimental-vulkan-kernels)
- [Dense precision](#dense-precision)
- [Router and draft precision](#router-and-draft-precision)
- [Reproduce](#reproduce)

</details>

**Archived configuration.** See the [earlier measurements and limits](../../ARCHIVE.md).

> **Archived experiment.** The [BF16 router trial](../../experiments/q397-router/) reached a median of 25.78 tok/s with all 55 control verdicts unchanged. The [Q4 projection trial](../../experiments/q397-dense/) reached 27.75 tok/s and lost two reasoning checks. Both fell short of 30 tok/s on the mixed workload.

[Preset](preset.json) · [Weight checksums](weights.json) · [Patch](../../engines/llama-qwen/engine.patch) · [Build](../../docs/BUILD.md) · [Run](../../docs/RUN.md)

**24.82 tok/s on two systems**　/　No matched single-station measurement　/　262,144 context

## Same hardware, two builds

**22.37 → 24.82 tok/s (+10.95%).** The later configuration was faster in **20 of 20** fixed-length generations. Median time to first token was 826 ms in the [earlier run](earlier-pair.json) and 833 ms in the [later run](measurements.json). The token counts and recorded output digests matched across all 76 requests, including warm-up and correctness checks. That includes the same seven errors in standard mode.

Both builds used a 262,144-token context and a three-token DFlash draft on the pair. The later one added Vulkan command replay and local expert loading. This is a whole-build comparison. The table on the front page leaves the one-node column blank because both runs used two machines.

![Two-station decode rates before and after the engine changes](../../assets/qwen35-397b-a17b.svg)

The fastest prompt was **Rust · CSV parser** at 32.61 tok/s. The slowest was **RU · weather** at 17.60 tok/s.

## Experimental graph reuse

[Six verification widths on the same pair](../../experiments/dflash-graphs/) · A scheduler per width reduced graph rebuilds from 773 to 95 in 1,251 steps. The new policy reached 23.65 tok/s against 16.63 with shared state. The original fixed-width preset above had a higher median.

## What changed

### Local expert reads and a cached Vulkan reduction path

This 397B model uses a separate llama.cpp build. Both machines store the indexed GGUF shards. The coordinator splits tensor work equally over two RPC devices. A local Vulkan draft checks up to three proposed tokens per step.

| Part of the engine | Implementation |
| :-- | :-- |
| [Expert loading](../../engines/llama-qwen/engine.patch#L421) | `GGML_MS_LOCAL71=qw397` identifies the pinned tensor layout. The remote process reads matching expert slices from its own disk. The identity checks guard against mixing shards. |
| [Repeated graph execution](../../engines/llama-qwen/engine.patch#L735) | `GGML_MS_TAG67=1` associates submissions with graph IDs. The Vulkan side can reuse eligible work when `GGML_MS_REPLAY67=1`. |
| [Host memory](../../engines/llama-qwen/engine.patch#L1600) | `GGML_MS_CACHED129=on` prefers a cached coherent mapping for eligible partial sums. The fallback stays available. |
| [Synchronization](../../engines/llama-qwen/engine.patch#L1707) | `GGML_MS_TP65=short` changes the short wait before reductions while preserving the GPU fence and memory barriers. |
| [Weight staging](../../engines/llama-qwen/engine.patch#L2527) | The direct I/O loader uses staged reads. This is a startup change and is separate from the steady-state decode measurement. |

The target and the standalone DFlash draft are distinct files. The helper adds the exact target output and embedding tensors missing from the downloaded draft. Use the matching two RPC processes and one HTTP coordinator.

## Measurement details

| Hardware | Median tok/s | Pooled tok/s | Median TTFT | Standard / 24 | Thinking / 24 |
| :-- | --: | --: | --: | --: | --: |
| Pair | 24.82 | 24.33 | 833 ms | 17 | 24 |

[Raw measurements](measurements.json) cover 20 sequential 320-token generations per configuration. The two sets of 24 strict checks use separate prompts. The comparison measures the whole configuration. Individual patches have no isolated gain assigned here.

**Near the context limit.** A separate input with 260,842 tokens produced 320 output tokens at 11.94 tok/s. This checks capacity and decode speed. Accuracy across the whole window requires its own test.

## Experimental Vulkan kernels

The [IQ3_S microbenchmark](../../experiments/iq3-s/) includes seven optional patches, a bitwise output check and 532 timing rows. None was consistently faster than the reference. These kernels are separate from the published preset.

The [Q8_0 dense projection experiment](../../experiments/q8-0/) tested six more shaders. A 6.50% reduction on one buffer fell to 0.60% when we rotated builds across seven trials with twelve buffers. Both benchmarks and 1,320 timing records are included. The reference build stays unchanged.

## Dense precision

In a [second experiment](../../experiments/q397-dense/) the loader can substitute **375 dense weight matrices**. We kept routed experts and DFlash at the same precision. The experimental Q5_0 overlay reached 26.56 tok/s and Q4_0 reached 27.28 tok/s pooled, against 24.72 for the matching Q8_0 control. Their thinking-mode scores were 22/24 and 22/24. The [converter](../../experiments/q397-dense/convert.cpp), [loader](../../experiments/q397-dense/loader.patch) and [full 76-request procedure](../../experiments/q397-dense/#reproduce) are available separately.

![Decode and quality by matrix format](../../assets/q397-dense.svg)

## Router and draft precision

We [compared four combinations](../../experiments/q397-router/) of two router formats and two standalone DFlash variants. The [BF16 converter](../../experiments/q397-router/convert.cpp) checks all 125,829,120 F32 inputs before reducing storage by 240 MiB per full copy. The [Q8_0 draft](q8.json) is a separate change. The full BF16 run with Q4_K_M drafting achieved 25.33 tok/s pooled and 17/24 direct, 24/24 thinking. All 55 functional and scoring verdicts agreed with the control. Only 2 of 20 timed outputs matched byte-for-byte. The 2.47% pooled gain comes from one full comparison. We kept the original preset for reproducibility.

![Router and draft screen](../../assets/q397-router.svg)

## Reproduce

| Input | Source revision | Files |
| :-- | :-- | --: |
| model | [unsloth/Qwen3.5-397B-A17B-GGUF @ da33c16f](https://huggingface.co/unsloth/Qwen3.5-397B-A17B-GGUF/tree/da33c16fa4440f831149fcf53b98a22bc07785e5) | 5 |
| draft | [Anbeeld/Qwen3.5-397B-A17B-DFlash-GGUF @ 6ce950f6](https://huggingface.co/Anbeeld/Qwen3.5-397B-A17B-DFlash-GGUF/tree/6ce950f6bcf8a73af590d2e65925c7e2c69844a8) | 1 |

From the repository root, prepare each engine once per host. Skip the first lines for trees you already prepared. The [weight guide](../../docs/WEIGHTS.md) describes the additional conversion steps.

```sh
native/build/prepare llama-qwen
bash tools/build.sh llama-qwen
```

On each station, set `ROOT` to an owner-only directory outside the clone. Review the pinned download commands, fetch those files, then check every input.

```bash
export MODEL=qwen35-397b-a17b
export ROOT="$HOME/strix-data"
native/build/weights plan "$MODEL" "$ROOT"
# After fetching the files
native/build/weights verify "$MODEL" "$ROOT"
```

Assemble the draft with [derive q397](../../native/src/derive.cpp). See the [standalone draft instructions](../../docs/WEIGHTS.md#qwen35-397b-standalone-draft).

Follow the [two-host launch guide](../../docs/RUN.md) for the transport setup and role order. The launcher reads [preset.json](preset.json). Once the server is ready on A, run this check there.

```sh
native/build/bench --model qwen35-397b-a17b --family qwen --port 8080 --suite speed --out qwen35-397b-a17b.jsonl
```
