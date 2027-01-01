# Qwen3.8 Flash Next · GSQ-RCO Q2_0

**[Home](../../README.md) · [Models](../../MODELS.md) · [Setup](../../docs/README.md) · [C++ & HIP](../../PATCHES.md) · [Results](../../RESULTS.md)**

[What changed](#what-changed) · [Measurement details](#measurement-details) · [Client-side streaming](#client-side-streaming) · [Reproduce](#reproduce)

[Build `qwen-fast-pair`](#accelerated-build) · [Preset](preset.json) · [Weights](weights.json) · [Connect the hosts](../../docs/RUN.md)

<!-- profile -->
## Current two-GPU API

**93.04 tok/s median** · 94.40 pooled · 181 ms to first token · 256K context

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/api-qwen38-flash-next-q2-small-v12a9fec579a3.svg">
  <img alt="Earlier and current two-GPU API decode rates by prompt" src="../../assets/api-qwen38-flash-next-q2-v388f145783ff.svg">
</picture>

The same ten prompts were run at two different times. Each answer has 320 tokens. Across all 20 requests, median decode went from **90.06** to **93.04 tok/s**. The current API generated tokens faster on 16 of 20 requests. Adding up the time from each request to its last token gives 72.78 s for the earlier run and 71.26 s for the current run.

The current profile passed 11/24 graded tasks with reasoning off and 24/24 with reasoning on. To estimate the tuning effect, use the matched engine tests below. They check the output of each response.

[Current API measurements](../../experiments/verified-drafts/api/qwen38-flash-next-q2.json) · [Procedure and patch](../../experiments/verified-drafts/api/). The same model ran on the installed binaries through a loopback endpoint. The engine experiments below retain their original timings.

### Matched engine tests

We compared `line6` with `base` using both hosts for one response. We ran each set once in each order. Throughput pools tokens and time after the first token. First-token times are medians.

| Test | Pooled tok/s before → after | First token, ms | Change | Faster prompts | Matched responses |
| :-- | --: | --: | --: | --: | --: |
| Tuning · 320 tokens | 93.43 → 95.05 | 181.3 → 182.6 | +1.73% | 10/10 | 20/20 |
| Other prompts · fresh | 90.26 → 94.73 | 212.2 → 204.0 | +4.95% | 12/12 | 24/24 |

We count a prompt as faster if its two responses together improved. A match requires the same output digest, token count and stop reason. The other prompts were held out during tuning and used a 1,024-token limit.

**Answer checks** · 3/4 basic checks, 11/24 with reasoning off and 24/24 with reasoning on. Across all 52 checks, 52 verdicts and 52 outputs matched the control.

Serving profile · `--read-ahead line6` · [Engine change](../../experiments/read-ahead/payload/) · [Settings](../../experiments/read-ahead/profiles.json) · [Build and launch](../../experiments/read-ahead/METHOD.md) · [Results and controls](../../experiments/read-ahead/)

<details>
<summary>Reproduce the read-ahead test on both hosts</summary>

For the standard accelerated build, use [the full patch set](#accelerated-build). These commands reproduce only the earlier read-ahead comparison.

Start in the repository root with the [native tools](../../docs/BUILD.md) and [verified weights](../../docs/WEIGHTS.md). Use fresh directories for this build. The source preparation step checks the original engine patches first.

~~~bash
(
  set -eu
  export SRC_DIR="$PWD/work/read-qwen38-flash-next-q2-line6"
  export BUILD_DIR="$PWD/build/read-qwen38-flash-next-q2-line6"
  native/build/prepare --out "$SRC_DIR" gufo-rx4 muse
  bash experiments/read-ahead/apply.sh "$SRC_DIR/gufo-rx4" gufo
  bash experiments/read-ahead/apply.sh "$SRC_DIR/gufo-rx4" payload
  bash tools/build.sh gufo-rx4
)
~~~

Set `ROOT` and `RAIL` and follow the [two-host setup](../../docs/RUN.md) for Gufo. Preview the command on each host. Use `rank0` on A and `rank1` on B. To start, append `--run` on A first, then on B.

~~~bash
ROLE=rank0  # rank1 on B
native/build/launch qwen38-flash-next-q2 "$ROLE" --root "$ROOT" --rail "$RAIL" \
  --build "$PWD/build/read-qwen38-flash-next-q2-line6" --read-ahead line6
~~~

The launcher adds these settings to the original preset on both hosts.

~~~text
GUFO_MS_TP_COVER=1
GUFO_MS_TP_WARM_MB=6
STRIX_HINT_STEP=4
~~~

</details>
<!-- /profile -->

## Accelerated build

<!-- accelerated-source -->
**[Build the accelerated profile](../../experiments/verified-drafts/README.md#prepare-the-accelerated-engines)** · `qwen-fast-pair` · [Patch order and checksums](../../experiments/verified-drafts/profiles.json)

In the build guide, set `profile=qwen-fast-pair` on both hosts. To verify the patch files locally before you build, run `native/build/prepare --profile qwen-fast-pair --check` from the repository root.

[Final C++ patch](../../experiments/edit-cursor/flash-q2.patch) · [Edit prediction](../../experiments/edit-cursor/README.md) · [56 paired requests](../../experiments/edit-cursor/results/flash-q2.json) · [First draft patch](../../experiments/verified-drafts/qwen.patch)

[Original engine versus the full profile](../../experiments/engine-pairs/README.md) · [Paired timing data](../../experiments/engine-pairs/results/flash-q2.json)
<!-- /accelerated-source -->

[Patch](../../engines/gufo/engine.patch)

<details>
<summary>Related experiments on this model</summary>

[Prefix reuse test](../../experiments/dialogue/) · 2 GiB of RAM cache per process in the comparison. See the first visible text, total time and correction checks.

[Branch switching with C++](../../experiments/dialogue/README.md#flash-next-with-2-gib) · Add `--defer-short-turns` to the full `qwen-fast-pair` recipe. Use `--read-ahead line6 --branch-cache 2` on both hosts. The [measurement file](../../experiments/dialogue/switches/flash-q2.json) includes the same-cache comparison.

[Two-host loader tests](../../experiments/paired-rows/) · [Reader patch](../../experiments/paired-rows/rows.patch) · [Reproduce the loader comparison](../../experiments/paired-rows/#reproduce-the-comparison)

</details>

## Earlier measurements

<details>
<summary>Original preset and per-prompt chart</summary>

**90.06 tok/s on two systems**　/　65.87 on one　/　**+36.72%**　/　262,144 context

[Decode rates by prompt for Qwen3.8 Flash Next](../../assets/qwen38-flash-next-q2.svg)

The fastest prompt was **Rust · CSV parser** at 161.53 tok/s. The slowest was **RU · railways** at 65.04 tok/s. The largest relative improvement was on **EN · sky colour** (68.58 → 95.26 tok/s).

</details>

## What changed

### Native Q2_0 experts and a selective conversion step

Routed experts account for most of this model’s weight traffic. The preparation tool leaves the expert bytes in GSQ-RCO Q2_0 and repacks the auxiliary tensors that this Gufo path cannot read directly. The resulting checkpoint is specific to this engine.

| Part of the engine | Implementation |
| :-- | :-- |
| [Four receive windows](../../engines/gufo/rx4.patch#L19) | This profile uses the RX4 transport on **both** ranks. It can post a receive one operation earlier after checking completion. Build `gufo-rx4` separately. |
| [Native expert path](../../engines/gufo/engine.patch#L5893) | Dispatch the routed down projection through the Q2_0 kernel. The paired gate and up projections have their own launch. |
| [Format checks](../../engines/gufo/engine.patch#L6162) | The loader recognizes the Q2_0 expert triplet. Its packed layout stays intact. |
| [Overlap](../../engines/gufo/engine.patch#L5697) | `GUFO_MS_TP_OVERLAP=1` selects the same decode schedule on both ranks. |
| [Candidate screening](../../engines/gufo/engine.patch#L6375) | `GUFO_MS_TP_SCREEN34=1` enables the paired screening path. `GUFO_MS_TP_PRIME=1` also enables priming on the decode side. |

The downloaded GGUF alone is insufficient for this preset. Run the auxiliary conversion on both hosts or copy the checked output. Keep the original and the converted first shard separate.

## Measurement details

These measurements describe the original run. The current API result is [at the top](#current-two-gpu-api).

| Hardware | Median tok/s | Pooled tok/s | Median TTFT | Standard / 24 | Thinking / 24 |
| :-- | --: | --: | --: | --: | --: |
| Single | 65.87 | 71.34 | 243 ms | 11 | 24 |
| Pair | 90.06 | 92.45 | 186 ms | 11 | 24 |

[Raw measurements](measurements.json) cover 20 sequential 320-token generations per configuration. The two sets of 24 strict checks use separate prompts. The comparison measures the whole configuration. Individual patches have no isolated gain assigned here.

**Near the context limit.** A separate input with 260,842 tokens produced 320 output tokens at 72.94 tok/s. This checks capacity and decode speed. Accuracy across the whole window requires its own test.

## Client-side streaming

The [stream-language comparison](../../experiments/stream-languages/) used four real responses from this model. Checking markers and boundaries in a replay took **640.79 µs in Python, 14.59 µs in C++ and 34.90 µs in Rust** per 320-token response. All 20 visible answers matched across the tested paths.

## Reproduce

The commands below run the original preset. For the tuned variant, use the [profile and build instructions](#matched-engine-tests).

| Input | Source revision | Files |
| :-- | :-- | --: |
| model | [ISTA-DASLab/Qwen3.8-Flash-Next-GSQ-RCO-GGUF @ c3e6af47](https://huggingface.co/ISTA-DASLab/Qwen3.8-Flash-Next-GSQ-RCO-GGUF/tree/c3e6af47c7b11706ce9e81bf93044468c696c2aa) | 2 |
| draft | [incoai/Qwen3.8-Flash-Next-DFlash2-GGUF @ d56d2e82](https://huggingface.co/incoai/Qwen3.8-Flash-Next-DFlash2-GGUF/tree/d56d2e82bb0073892a57fe3100177cb078630b94) | 1 |

From the repository root, prepare each engine once per host. Skip the first lines for trees you already prepared. The [weight guide](../../docs/WEIGHTS.md) describes the additional conversion steps.

```sh
native/build/prepare gufo-rx4 muse llama-qwen
bash tools/build.sh gufo-rx4
bash tools/build.sh llama-qwen
```

On each station, set `ROOT` to an owner-only directory outside the clone. Review the pinned download commands, fetch those files, then check every input.

```bash
export MODEL=qwen38-flash-next-q2
export ROOT="$HOME/strix-data"
native/build/weights plan "$MODEL" "$ROOT"
# After fetching the files
native/build/weights verify "$MODEL" "$ROOT"
```

Prepare the first shard with [derive fast](../../native/src/fast.cpp). Follow the [Q2 instructions](../../docs/WEIGHTS.md#flash-next-q2-auxiliary-tensors) for the required converter build.

Follow the [two-host launch guide](../../docs/RUN.md) for the transport setup and role order. The launcher reads [preset.json](preset.json). Once the server is ready on A, run this check there.

```sh
native/build/bench --model qwen38-flash-next-q2 --family qwen --port 8080 --suite speed --out qwen38-flash-next-q2.jsonl
```
