# Muse Glimmer 1.5 30B · INT4

**[Home](../../README.md) · [Models](../../MODELS.md) · [Setup](../../docs/README.md) · [C++ & HIP](../../PATCHES.md) · [Results](../../RESULTS.md)**

[What changed](#what-changed) · [Measurement details](#measurement-details) · [Reproduce](#reproduce)

[Build `glimmer-pair`](#accelerated-build) · [Preset](preset.json) · [Weights](weights.json) · [Connect the hosts](../../docs/RUN.md)

<!-- profile -->
## Current two-GPU API

**43.81 tok/s median** · 44.04 pooled · 396 ms to first token · 1M context

The chart uses the reference build. The [branch cache and early-edit patch](../../experiments/dialogue/README.md#return-to-a-branch-with-1-gib) have a separate comparison.

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/api-muse-glimmer-15-30b-small-v4cf2ca6490a5.svg">
  <img alt="Earlier and current two-GPU API decode rates by prompt" src="../../assets/api-muse-glimmer-15-30b-v7c1cc1ffc223.svg">
</picture>

The same ten prompts were run at two different times. Each answer has 320 tokens. Across all 10 requests, median decode went from **39.32** to **43.81 tok/s**. The current API generated tokens faster on 6 of 10 requests. Adding up the time from each request to its last token gives 79.82 s for the earlier run and 76.37 s for the current run.

The current profile passed 11/24 graded tasks with reasoning off and 24/24 with reasoning on. Muse generated different text in the two API runs. To estimate the tuning effect, use the matched engine tests below. They check the output of each response.

[Current API measurements](../../experiments/verified-drafts/api/muse-glimmer-15-30b.json) · [Procedure and patch](../../experiments/verified-drafts/api/). The same model ran on the installed binaries through a loopback endpoint. The engine experiments below retain their original timings.

### Matched engine tests

We compared `stride-draft` with `base` using both hosts for one response. We ran each set once in each order. Throughput pools tokens and time after the first token. First-token times are medians.

| Test | Pooled tok/s before → after | First token, ms | Change | Faster prompts | Matched responses |
| :-- | --: | --: | --: | --: | --: |
| Tuning · 320 tokens | 42.44 → 42.93 | 393.8 → 391.5 | +1.15% | 8/10 | 20/20 |
| Other prompts · fresh | 50.19 → 51.11 | 402.2 → 402.0 | +1.84% | 12/12 | 24/24 |

We count a prompt as faster if its two responses together improved. A match requires the same output digest, token count and stop reason. The other prompts were held out during tuning and used a 1,024-token limit.

**Answer checks** · 3/4 basic checks, 11/24 with reasoning off and 24/24 with reasoning on. Across all 52 checks, 52 verdicts and 52 outputs matched the control.

Serving profile · `--read-ahead stride-draft` · [Engine change](../../experiments/read-ahead/gufo/) · [Settings](../../experiments/read-ahead/profiles.json) · [Build and launch](../../experiments/read-ahead/METHOD.md) · [Results and controls](../../experiments/read-ahead/)

<details>
<summary>Reproduce the read-ahead test on both hosts</summary>

For the standard accelerated build, use [the full patch set](#accelerated-build). These commands reproduce only the earlier read-ahead comparison.

Start in the repository root with the [native tools](../../docs/BUILD.md) and [verified weights](../../docs/WEIGHTS.md). Use fresh directories for this build. The source preparation step checks the original engine patches first.

~~~bash
(
  set -eu
  export SRC_DIR="$PWD/work/read-muse-glimmer-15-30b-stride-draft"
  export BUILD_DIR="$PWD/build/read-muse-glimmer-15-30b-stride-draft"
  native/build/prepare --out "$SRC_DIR" gufo-rx4 muse
  bash experiments/read-ahead/apply.sh "$SRC_DIR/gufo-rx4" gufo
  bash tools/build.sh gufo-rx4
)
~~~

Set `ROOT` and `RAIL` and follow the [two-host setup](../../docs/RUN.md) for Gufo. Preview the command on each host. Use `rank0` on A and `rank1` on B. To start, append `--run` on A first, then on B.

~~~bash
ROLE=rank0  # rank1 on B
native/build/launch muse-glimmer-15-30b "$ROLE" --root "$ROOT" --rail "$RAIL" \
  --build "$PWD/build/read-muse-glimmer-15-30b-stride-draft" --read-ahead stride-draft
~~~

The launcher adds these settings to the original preset on both hosts.

~~~text
GUFO_MS_TP_MUCOST=2
STRIX_HINT_STEP=8
~~~

</details>
<!-- /profile -->

## Accelerated build

<!-- accelerated-source -->
**[Build the accelerated profile](../../experiments/verified-drafts/README.md#prepare-the-accelerated-engines)** · `glimmer-pair` · [Patch order and checksums](../../experiments/verified-drafts/profiles.json)

In the build guide, set `profile=glimmer-pair` on both hosts. To verify the patch files locally before you build, run `native/build/prepare --profile glimmer-pair --check` from the repository root.

[Final C++ patch](../../experiments/edit-cursor/muse.patch) · [Edit prediction](../../experiments/edit-cursor/README.md) · [56 paired requests](../../experiments/edit-cursor/results/muse.json) · [First draft patch](../../experiments/verified-drafts/muse.patch)

[Original engine versus the full profile](../../experiments/engine-pairs/README.md) · [Paired timing data](../../experiments/engine-pairs/results/muse.json)
<!-- /accelerated-source -->

**Switching between files?** The [optional branch build](../../experiments/dialogue/README.md#return-to-a-branch-with-1-gib) adds [short-fork deferral](../../experiments/dialogue/early-fork.patch) on top of the profile above. Its 1 GiB limit and timing tests are specific to the conversation experiment.

[Patch](../../engines/muse/engine.patch)

<details>
<summary>Related experiments on this model</summary>

[Prefix reuse test](../../experiments/dialogue/) · 2 GiB of RAM cache per process in the comparison. See the first visible text, total time and correction checks.

</details>

## Earlier measurements

<details>
<summary>Original preset and per-prompt chart</summary>

**39.32 tok/s on two systems**　/　31.33 on one　/　**+25.48%**　/　1,048,576 context

[Decode rates by prompt for Muse Glimmer 1.5 30B](../../assets/muse-glimmer-15-30b.svg)

The fastest prompt was **Rust · CSV parser** at 119.57 tok/s. The slowest was **RU · railways** at 26.57 tok/s. The largest relative improvement was on **RU · railways** (20.75 → 26.57 tok/s).

</details>

## What changed

### Packed attention tiles for an INT4 target and assistant

Gufo loads the Muse extension. Its paired path converts local KV tiles, partitions the vocabulary projection and handles the initial prompt separately. This was a text-only run.

| Part of the engine | Implementation |
| :-- | :-- |
| [KV layout](../../engines/muse/engine.patch#L231) | Convert local KV heads using the extension’s normal conversion, including the final physical tile. |
| [Vocabulary](../../engines/muse/engine.patch#L425) | `GUFO_MS_TP_MU_VOC=both` selects the paired vocabulary configuration. |
| [Attention](../../engines/muse/engine.patch#L871) | `GUFO_MS_TP_MU47=1` enables the model-specific paired attention implementation. |
| [Prompt processing](../../engines/muse/engine.patch#L1206) | `GUFO_MS_TP_MU_PROMPT=1` enables the paired prompt path. |

The main weights and the assistant are separate INT4 directories. Install the Muse extension when building Gufo. This run used ten timed prompts in reverse order.

## Measurement details

These measurements describe the original run. The current API result is [at the top](#current-two-gpu-api).

| Hardware | Median tok/s | Pooled tok/s | Median TTFT | Standard / 24 | Thinking / 24 |
| :-- | --: | --: | --: | --: | --: |
| Single | 31.33 | 33.34 | 350 ms | 11 | 24 |
| Pair | 39.32 | 41.82 | 354 ms | 11 | 24 |

[Raw measurements](measurements.json) cover 10 sequential 320-token generations per configuration. The two sets of 24 strict checks use separate prompts. The comparison measures the whole configuration. Individual patches have no isolated gain assigned here.

**Near the context limit.** A separate input with 1,045,426 tokens produced 320 output tokens at 12.12 tok/s. This checks capacity and decode speed. Accuracy across the whole window requires its own test.

## Reproduce

The commands below run the original preset. For the tuned variant, use the [profile and build instructions](#matched-engine-tests).

| Input | Source revision | Files |
| :-- | :-- | --: |
| model | [meta-models/Muse-Glimmer-1.5-30B-INT4 @ a40eef96](https://huggingface.co/meta-models/Muse-Glimmer-1.5-30B-INT4/tree/a40eef960bfbb0afd41ced4ba1fc168f46d968bf) | 16 |
| draft | [meta-models/Muse-Glimmer-1.5-30B-INT4-assistant @ 1966a87a](https://huggingface.co/meta-models/Muse-Glimmer-1.5-30B-INT4-assistant/tree/1966a87abdb368b106ae19d1382667ecf6d0b928) | 7 |

From the repository root, prepare each engine once per host. Skip the first lines for trees you already prepared. The [weight guide](../../docs/WEIGHTS.md) describes the additional conversion steps.

```sh
native/build/prepare gufo muse
bash tools/build.sh gufo
```

On each station, set `ROOT` to an owner-only directory outside the clone. Review the pinned download commands, fetch those files, then check every input.

```bash
export MODEL=muse-glimmer-15-30b
export ROOT="$HOME/strix-data"
native/build/weights plan "$MODEL" "$ROOT"
# After fetching the files
native/build/weights verify "$MODEL" "$ROOT"
```

Follow the [two-host launch guide](../../docs/RUN.md) for the transport setup and role order. The launcher reads [preset.json](preset.json). Once the server is ready on A, run this check there.

```sh
native/build/bench --model muse-glimmer-15-30b --family muse --port 8080 --suite speed --out muse-glimmer-15-30b.jsonl
```
