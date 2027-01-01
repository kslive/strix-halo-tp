# Qwen4-35B-A3B Uncensored · UD-Q4_K_XL

**[Home](../../README.md) · [Models](../../MODELS.md) · [Setup](../../docs/README.md) · [C++ & HIP](../../PATCHES.md) · [Results](../../RESULTS.md)**

[What changed](#what-changed) · [Measurement details](#measurement-details) · [Client-side streaming](#client-side-streaming) · [Reproduce](#reproduce)

[Build `qwen4-uncensored-pair`](#accelerated-build) · [Preset](preset.json) · [Weights](weights.json) · [Connect the hosts](../../docs/RUN.md)

<!-- profile -->
## Current two-GPU API

**128.16 tok/s median** · 133.07 pooled · 68 ms to first token · 1M context

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/api-qwen4-35b-a3b-uncensored-small-v9a4ed2fd7b11.svg">
  <img alt="Earlier and current two-GPU API decode rates by prompt" src="../../assets/api-qwen4-35b-a3b-uncensored-vc8f919519410.svg">
</picture>

The same ten prompts were run at two different times. Each answer has 320 tokens. Across all 20 requests, median decode went from **120.29** to **128.16 tok/s**. The current API generated tokens faster on 17 of 20 requests. Adding up the time from each request to its last token gives 51.45 s for the earlier run and 49.34 s for the current run.

The current profile passed 8/24 graded tasks with reasoning off and 22/24 with reasoning on. To estimate the tuning effect, use the matched engine tests below. They check the output of each response.

[Current API measurements](../../experiments/verified-drafts/api/qwen4-35b-a3b-uncensored.json) · [Procedure and patch](../../experiments/verified-drafts/api/). The same model ran on the installed binaries through a loopback endpoint. The engine experiments below retain their original timings.

### Matched engine tests

We compared `size3` with `base` using both hosts for one response. We ran each set once in each order. Throughput pools tokens and time after the first token. First-token times are medians.

| Test | Pooled tok/s before → after | First token, ms | Change | Faster prompts | Matched responses |
| :-- | --: | --: | --: | --: | --: |
| Tuning · 320 tokens | 125.19 → 134.72 | 120.0 → 118.0 | +7.62% | 10/10 | 20/20 |
| Long · up to 2,048 | 146.96 → 149.41 | 134.6 → 134.6 | +1.67% | 7/10 | 20/20 |
| Other prompts · fresh | 133.58 → 136.10 | 141.9 → 140.9 | +1.89% | 10/12 | 24/24 |
| Other prompts · mixed | 132.83 → 134.28 | 144.0 → 146.8 | +1.09% | 10/12 | 24/24 |

We count a prompt as faster if its two responses together improved. A match requires the same output digest, token count and stop reason. The other prompts were held out during tuning and used a 1,024-token limit. Both fresh runs started after a reload and warm-up. In the mixed test, the forward pass followed a longer workload.

**Answer checks** · 3/4 basic checks, 8/24 with reasoning off and 22/24 with reasoning on. Across all 52 checks, 52 verdicts and 52 outputs matched the control.

Serving profile · `--read-ahead size3` · [Engine change](../../experiments/read-ahead/payload/) · [Settings](../../experiments/read-ahead/profiles.json) · [Build and launch](../../experiments/read-ahead/METHOD.md) · [Results and controls](../../experiments/read-ahead/)

<details>
<summary>Reproduce the read-ahead test on both hosts</summary>

For the standard accelerated build, use [the full patch set](#accelerated-build). These commands reproduce only the earlier read-ahead comparison.

Start in the repository root with the [native tools](../../docs/BUILD.md) and [verified weights](../../docs/WEIGHTS.md). Use fresh directories for this build. The source preparation step checks the original engine patches first.

~~~bash
(
  set -eu
  export SRC_DIR="$PWD/work/read-qwen4-35b-a3b-uncensored-size3"
  export BUILD_DIR="$PWD/build/read-qwen4-35b-a3b-uncensored-size3"
  native/build/prepare --out "$SRC_DIR" gufo-rx4 muse
  bash experiments/read-ahead/apply.sh "$SRC_DIR/gufo-rx4" gufo
  bash experiments/read-ahead/apply.sh "$SRC_DIR/gufo-rx4" payload
  bash tools/build.sh gufo-rx4
)
~~~

Set `ROOT` and `RAIL` and follow the [two-host setup](../../docs/RUN.md) for Gufo. Preview the command on each host. Use `rank0` on A and `rank1` on B. To start, append `--run` on A first, then on B.

~~~bash
ROLE=rank0  # rank1 on B
native/build/launch qwen4-35b-a3b-uncensored "$ROLE" --root "$ROOT" --rail "$RAIL" \
  --build "$PWD/build/read-qwen4-35b-a3b-uncensored-size3" --read-ahead size3
~~~

The launcher adds these settings to the original preset on both hosts.

~~~text
GUFO_MS_TP_WARM_MB=8
STRIX_HINT_STEP=4
STRIX_PAYLOAD=3
~~~

</details>
<!-- /profile -->

## Accelerated build

<!-- accelerated-source -->
**[Build the accelerated profile](../../experiments/verified-drafts/README.md#prepare-the-accelerated-engines)** · `qwen4-uncensored-pair` · [Patch order and checksums](../../experiments/verified-drafts/profiles.json)

In the build guide, set `profile=qwen4-uncensored-pair` on both hosts. To verify the patch files locally before you build, run `native/build/prepare --profile qwen4-uncensored-pair --check` from the repository root.

[Final C++ patch](../../experiments/paired-rows/uncensored.patch) · [Loading across two hosts](../../experiments/paired-rows/mixed.md) · [First draft patch](../../experiments/verified-drafts/qwen.patch)

[Original engine versus the full profile](../../experiments/engine-pairs/README.md) · [Paired timing data](../../experiments/engine-pairs/results/uncensored.json)
<!-- /accelerated-source -->

[Patch](../../engines/gufo/engine.patch) · [Long answers](../../experiments/gufo-cover/long/)

<details>
<summary>Related experiments on this model</summary>

[Prefix reuse test](../../experiments/dialogue/) · 8 GiB of RAM cache per process in the comparison. See the first visible text, total time and correction checks.

[C++ expert row loader and timing data](../../experiments/fast-start/)

</details>

## Earlier measurements

<details>
<summary>Original preset and per-prompt chart</summary>

**120.29 tok/s on two systems**　/　104.66 on one　/　**+14.94%**　/　1,048,576 context

[Decode rates by prompt for Qwen4-35B-A3B Uncensored](../../assets/qwen4-35b-a3b-uncensored.svg)

The fastest prompt was **Rust · CSV parser** at 211.57 tok/s. The slowest was **RU · railways** at 88.86 tok/s. The largest relative improvement was on **EN · short story** (82.91 → 108.80 tok/s).

</details>

## What changed

### Parallel verification with the standard DFlash2 drafter

The alternative checkpoint uses the same paired shortlist and verification cost policy as the standard 35B. It uses just the general DFlash2 draft. Its first shard and its score distribution differ from the standard checkpoint.

[![Both ranks run the draft, project different vocabulary rows, and merge candidates.](../../assets/dflash2-head.svg)](../../engines/gufo/engine.patch#L2370)

With `GUFO_MS_TP_DRAFT_HEAD=replicate`, each rank [runs the draft body](../../engines/gufo/engine.patch#L2370) on its own. For a full 248,320-row vocabulary, each rank [scores 124,160 rows](../../engines/gufo/engine.patch#L2380). Rank 1 sends its shortlist and hidden states. Rank 0 [checks the states and merges the candidates](../../engines/gufo/engine.patch#L2511). The target model still verifies proposed tokens. Sampling and constrained requests [skip this path](../../engines/gufo/engine.patch#L3306).

| Part of the engine | Implementation |
| :-- | :-- |
| [Output head](../../engines/gufo/engine.patch#L3306) | `GUFO_MS_TP_DRAFT_HEAD=replicate` enables paired draft projection on eligible greedy requests. |
| [Prefix selection](../../engines/gufo/engine.patch#L3366) | `GUFO_MS_TP_TABLE=0r` trades the cost of checking another position against the observed acceptance rate. |
| [Candidate screening](../../engines/gufo/engine.patch#L6375) | `GUFO_MS_TP_SCREEN34=1` enables the two-rank screening path with explicit checks on rank count and slot callbacks. |
| [Kernel selection](../../engines/gufo/engine.patch#L10566) | The narrow multiply lookup is shared with the standard 35B. The DBlaze attachment is absent from both ranks. |

Use the Uncensored source listed here even though its filenames look exactly like the standard version. Use the same verified general draft on both ranks.

## Measurement details

These measurements describe the original run. The current API result is [at the top](#current-two-gpu-api).

| Hardware | Median tok/s | Pooled tok/s | Median TTFT | Standard / 24 | Thinking / 24 |
| :-- | --: | --: | --: | --: | --: |
| Single | 104.66 | 108.12 | 50 ms | 10 | 21 |
| Pair | 120.29 | 127.38 | 65 ms | 8 | 22 |

[Raw measurements](measurements.json) cover 20 sequential 320-token generations per configuration. The two sets of 24 strict checks use separate prompts. The comparison measures the whole configuration. Individual patches have no isolated gain assigned here.

**Variable-length tasks.** Ten additional prompts produced 384–1162 tokens across the two runs. Their median changed from 171.03 to 216.97 tok/s. These timings are excluded from the fixed-length table. The pair lost 2 standard exact-match checks.

**Near the context limit.** A separate input with 1,045,294 tokens produced 320 output tokens at 84.55 tok/s. This checks capacity and decode speed. Accuracy across the whole window requires its own test.

The [optional verifier experiment](../../experiments/gufo-width/) compares two alternative cost models with the same control on both Qwen4 variants. It includes the source patch, six initial runs and a second Uncensored comparison. The median advantage of policy 100 fell from 1.58% to 0.13% on repeat.

## Client-side streaming

The [stream-language comparison](../../experiments/stream-languages/) used four real responses from this model. Checking markers and boundaries in a replay took **649.52 µs in Python, 7.65 µs in C++ and 33.28 µs in Rust** per 320-token response. All 20 visible answers matched across the tested paths.

## Reproduce

The commands below run the original preset. For the tuned variant, use the [profile and build instructions](#matched-engine-tests).

| Input | Source revision | Files |
| :-- | :-- | --: |
| model | [seanswlan-io/Qwen4-35B-A3B-Uncensored-UD-GGUF @ be205162](https://huggingface.co/seanswlan-io/Qwen4-35B-A3B-Uncensored-UD-GGUF/tree/be20516267b3f75be25ea34c3250a00ac06273eb) | 2 |
| draft | [gufo-org/Qwen4-35B-A3B-DFlash2-GGUF @ 66d7eb47](https://huggingface.co/gufo-org/Qwen4-35B-A3B-DFlash2-GGUF/tree/66d7eb473e4a26ce6331e7cf78a2551b439e341a) | 1 |

From the repository root, prepare each engine once per host. Skip the first lines for trees you already prepared. The [weight guide](../../docs/WEIGHTS.md) describes the additional conversion steps.

```sh
native/build/prepare gufo muse
bash tools/build.sh gufo
```

On each station, set `ROOT` to an owner-only directory outside the clone. Review the pinned download commands, fetch those files, then check every input.

```bash
export MODEL=qwen4-35b-a3b-uncensored
export ROOT="$HOME/strix-data"
native/build/weights plan "$MODEL" "$ROOT"
# After fetching the files
native/build/weights verify "$MODEL" "$ROOT"
```

Follow the [two-host launch guide](../../docs/RUN.md) for the transport setup and role order. The launcher reads [preset.json](preset.json). Once the server is ready on A, run this check there.

```sh
native/build/bench --model qwen4-35b-a3b-uncensored --family qwen --port 8080 --suite speed --out qwen4-35b-a3b-uncensored.jsonl
```
