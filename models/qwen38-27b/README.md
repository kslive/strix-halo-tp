# Qwen3.8-27B · UD-Q4_K_XL

**[Home](../../README.md) · [Models](../../MODELS.md) · [Setup](../../docs/README.md) · [C++ & HIP](../../PATCHES.md) · [Results](../../RESULTS.md)**

[What changed](#what-changed) · [Measurement details](#measurement-details) · [Reproduce](#reproduce)

[Build `qwen-27b-pair`](#accelerated-build) · [Preset](preset.json) · [Weights](weights.json) · [Connect the hosts](../../docs/RUN.md)

<!-- profile -->
## Current two-GPU API

**33.86 tok/s median** · 35.20 pooled · 322 ms to first token · 256K context

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/api-qwen38-27b-small-v0de82751b170.svg">
  <img alt="Earlier and current two-GPU API decode rates by prompt" src="../../assets/api-qwen38-27b-vd017d611ea93.svg">
</picture>

The same ten prompts were run at two different times. Each answer has 320 tokens. Across all 20 requests, median decode went from **32.91** to **33.86 tok/s**. The current API generated tokens faster on 20 of 20 requests. Adding up the time from each request to its last token gives 193.52 s for the earlier run and 187.71 s for the current run.

The current profile passed 11/24 graded tasks with reasoning off and 24/24 with reasoning on. To estimate the tuning effect, use the matched engine tests below. They check the output of each response.

[Current API measurements](../../experiments/verified-drafts/api/qwen38-27b.json) · [Procedure and patch](../../experiments/verified-drafts/api/). The same model ran on the installed binaries through a loopback endpoint. The engine experiments below retain their original timings.

### Matched engine tests

We compared `both-full` with `base` using both hosts for one response. We ran each set once in each order. Throughput pools tokens and time after the first token. First-token times are medians.

| Test | Pooled tok/s before → after | First token, ms | Change | Faster prompts | Matched responses |
| :-- | --: | --: | --: | --: | --: |
| Tuning · 320 tokens | 34.68 → 35.21 | 322.2 → 321.9 | +1.53% | 10/10 | 20/20 |
| Other prompts · fresh | 35.91 → 36.45 | 327.0 → 325.7 | +1.50% | 12/12 | 24/24 |

We count a prompt as faster if its two responses together improved. A match requires the same output digest, token count and stop reason. The other prompts were held out during tuning and used a 1,024-token limit.

**Answer checks** · 3/4 basic checks, 11/24 with reasoning off and 24/24 with reasoning on. Across all 52 checks, 52 verdicts and 52 outputs matched the control.

Serving profile · `--read-ahead both-full` · [Engine change](../../experiments/read-ahead/sliced/) · [Settings](../../experiments/read-ahead/profiles.json) · [Build and launch](../../experiments/read-ahead/METHOD.md) · [Results and controls](../../experiments/read-ahead/)

<details>
<summary>Reproduce the read-ahead test on both hosts</summary>

For the standard accelerated build, use [the full patch set](#accelerated-build). These commands reproduce only the earlier read-ahead comparison.

Start in the repository root with the [native tools](../../docs/BUILD.md) and [verified weights](../../docs/WEIGHTS.md). Use fresh directories for this build. The source preparation step checks the original engine patches first.

~~~bash
(
  set -eu
  export SRC_DIR="$PWD/work/read-qwen38-27b-both-full"
  export BUILD_DIR="$PWD/build/read-qwen38-27b-both-full"
  native/build/prepare --out "$SRC_DIR" gufo-rx4 muse
  bash experiments/read-ahead/apply.sh "$SRC_DIR/gufo-rx4" sliced
  bash tools/build.sh gufo-rx4
)
~~~

Set `ROOT` and `RAIL` and follow the [two-host setup](../../docs/RUN.md) for Gufo. Preview the command on each host. Use `rank0` on A and `rank1` on B. To start, append `--run` on A first, then on B.

~~~bash
ROLE=rank0  # rank1 on B
native/build/launch qwen38-27b "$ROLE" --root "$ROOT" --rail "$RAIL" \
  --build "$PWD/build/read-qwen38-27b-both-full" --read-ahead both-full
~~~

The launcher adds these settings to the original preset on both hosts.

~~~text
GUFO_MS_TP_FAST_ADD=1
GUFO_MS_TP_PRIME27=8
GUFO_MS_TP_WIDEADD=1
STRIX_FFN27=2
STRIX_IQ27=2
~~~

</details>
<!-- /profile -->

## Accelerated build

<!-- accelerated-source -->
**[Build the accelerated profile](../../experiments/verified-drafts/README.md#prepare-the-accelerated-engines)** · `qwen-27b-pair` · [Patch order and checksums](../../experiments/verified-drafts/profiles.json)

In the build guide, set `profile=qwen-27b-pair` on both hosts. To verify the patch files locally before you build, run `native/build/prepare --profile qwen-27b-pair --check` from the repository root.

[Final C++ patch](../../experiments/edit-cursor/dense.patch) · [Edit prediction](../../experiments/edit-cursor/README.md) · [56 paired requests](../../experiments/edit-cursor/results/dense.json) · [First draft patch](../../experiments/verified-drafts/dense.patch)

[Original engine versus the full profile](../../experiments/engine-pairs/README.md) · [Paired timing data](../../experiments/engine-pairs/results/dense.json)
<!-- /accelerated-source -->

[Patch](../../engines/gufo/engine.patch)

<details>
<summary>Related experiments on this model</summary>

[Prefix reuse test](../../experiments/dialogue/) · 2 GiB of RAM cache per process in the comparison. See the first visible text, total time and correction checks.

</details>

## Earlier measurements

<details>
<summary>Original preset and per-prompt chart</summary>

**32.91 tok/s on two systems**　/　26.14 on one　/　**+25.89%**　/　262,144 context

[Decode rates by prompt for Qwen3.8-27B](../../assets/qwen38-27b.svg)

The fastest prompt was **Python · LRU cache** at 60.86 tok/s. The slowest was **RU · railways** at 23.21 tok/s. The largest relative improvement was on **RU · weather** (18.33 → 23.59 tok/s).

</details>

## What changed

### WMMA attention and a transposed value cache

The dense 27B checkpoint needs a different optimization from the expert models. The pair uses a transposed value buffer and a specialized attention kernel for the 262,144-token layout.

| Part of the engine | Implementation |
| :-- | :-- |
| [Attention tile](../../engines/gufo/engine.patch#L635) | `GUFO_MS_TP_WM37=1` selects a WMMA path when the context, KV half and write policy satisfy its checks. |
| [Value storage](../../engines/gufo/engine.patch#L12334) | `GUFO_MS_TP_VT33=1` reserves a 4 GiB transposed value buffer per participating process for this shape. Leave memory headroom. |
| [Output selection](../../engines/gufo/engine.patch#L12375) | `GUFO_MS_TP_WIN27=1` enables tracking of the vocabulary winners. The paired projection also uses packed rows. |
| [Draft head](../../engines/gufo/engine.patch#L13309) | `GUFO_MS_TP_DHEAD27=1` enables the model-specific draft-head path. |

Start with the exact 256K profile. Changing the context can disable the attention path. Budget for the value buffer on each host.

## Measurement details

These measurements describe the original run. The current API result is [at the top](#current-two-gpu-api).

| Hardware | Median tok/s | Pooled tok/s | Median TTFT | Standard / 24 | Thinking / 24 |
| :-- | --: | --: | --: | --: | --: |
| Single | 26.14 | 26.99 | 332 ms | 11 | 24 |
| Pair | 32.91 | 34.12 | 327 ms | 11 | 24 |

[Raw measurements](measurements.json) cover 20 sequential 320-token generations per configuration. The two sets of 24 strict checks use separate prompts. The comparison measures the whole configuration. Individual patches have no isolated gain assigned here.

**Near the context limit.** A separate input with 260,842 tokens produced 320 output tokens at 16.72 tok/s. This checks capacity and decode speed. Accuracy across the whole window requires its own test.

## Reproduce

The commands below run the original preset. For the tuned variant, use the [profile and build instructions](#matched-engine-tests).

| Input | Source revision | Files |
| :-- | :-- | --: |
| model | [unsloth/Qwen3.8-27B-GGUF @ 4af51b35](https://huggingface.co/unsloth/Qwen3.8-27B-GGUF/tree/4af51b3542f775b0a8e4b310bfb3f17e01c306c9) | 1 |
| draft | [z-lab/Qwen3.8-27B-DFlash2-GGUF @ 2d9571f8](https://huggingface.co/z-lab/Qwen3.8-27B-DFlash2-GGUF/tree/2d9571f8ce46e151f61c6499c99dee6079e1d610) | 1 |

From the repository root, prepare each engine once per host. Skip the first lines for trees you already prepared. The [weight guide](../../docs/WEIGHTS.md) describes the additional conversion steps.

```sh
native/build/prepare gufo muse
bash tools/build.sh gufo
```

On each station, set `ROOT` to an owner-only directory outside the clone. Review the pinned download commands, fetch those files, then check every input.

```bash
export MODEL=qwen38-27b
export ROOT="$HOME/strix-data"
native/build/weights plan "$MODEL" "$ROOT"
# After fetching the files
native/build/weights verify "$MODEL" "$ROOT"
```

Follow the [two-host launch guide](../../docs/RUN.md) for the transport setup and role order. The launcher reads [preset.json](preset.json). Once the server is ready on A, run this check there.

```sh
native/build/bench --model qwen38-27b --family qwen --port 8080 --suite speed --out qwen38-27b.jsonl
```
