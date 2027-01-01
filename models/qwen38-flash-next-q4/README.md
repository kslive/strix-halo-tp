# Qwen3.8 Flash Next · UD-Q4_K_XL

**[Home](../../README.md) · [Models](../../MODELS.md) · [Setup](../../docs/README.md) · [C++ & HIP](../../PATCHES.md) · [Results](../../RESULTS.md)**

[What changed](#what-changed) · [Measurement details](#measurement-details) · [Single-station control](#single-station-control) · [Reproduce](#reproduce)

[Build `qwen-quality-pair`](#accelerated-build) · [Preset](preset.json) · [Weights](weights.json) · [Connect the hosts](../../docs/RUN.md)

<!-- profile -->
## Current two-GPU API

**76.98 tok/s median** · 80.39 pooled · 176 ms to first token · 256K context

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/api-qwen38-flash-next-q4-small-v9a07d916121c.svg">
  <img alt="Earlier and current two-GPU API decode rates by prompt" src="../../assets/api-qwen38-flash-next-q4-vcebf374fb48d.svg">
</picture>

The same ten prompts were run at two different times. Each answer has 320 tokens. Across all 20 requests, median decode went from **74.62** to **76.98 tok/s**. The current API generated tokens faster on 20 of 20 requests. Adding up the time from each request to its last token gives 86.02 s for the earlier run and 82.86 s for the current run.

The current profile passed 15/24 graded tasks with reasoning off and 23/24 with reasoning on. To estimate the tuning effect, use the matched engine tests below. They check the output of each response.

[Current API measurements](../../experiments/verified-drafts/api/qwen38-flash-next-q4.json) · [Procedure and patch](../../experiments/verified-drafts/api/). The same model ran on the installed binaries through a loopback endpoint. The engine experiments below retain their original timings.

### Matched engine tests

We compared `width-fixed` with `base` using both hosts for one response. We ran each set once in each order. Throughput pools tokens and time after the first token. First-token times are medians.

| Test | Pooled tok/s before → after | First token, ms | Change | Faster prompts | Matched responses |
| :-- | --: | --: | --: | --: | --: |
| Tuning · 320 tokens | 78.44 → 80.69 | 179.4 → 178.1 | +2.87% | 10/10 | 20/20 |
| Other prompts · fresh | 82.80 → 85.15 | 189.6 → 184.6 | +2.84% | 12/12 | 24/24 |

We count a prompt as faster if its two responses together improved. A match requires the same output digest, token count and stop reason. The other prompts were held out during tuning and used a 1,024-token limit.

**Answer checks** · 3/4 basic checks, 15/24 with reasoning off and 23/24 with reasoning on. Across all 52 checks, 52 verdicts and 52 outputs matched the control.

Serving profile · `--read-ahead width-fixed` · [Engine change](../../experiments/read-ahead/price/) · [Settings](../../experiments/read-ahead/profiles.json) · [Build and launch](../../experiments/read-ahead/METHOD.md) · [Results and controls](../../experiments/read-ahead/)

<details>
<summary>Reproduce the read-ahead test on both hosts</summary>

For the standard accelerated build, use [the full patch set](#accelerated-build). These commands reproduce only the earlier read-ahead comparison.

Start in the repository root with the [native tools](../../docs/BUILD.md) and [verified weights](../../docs/WEIGHTS.md). Use fresh directories for this build. The source preparation step checks the original engine patches first.

~~~bash
(
  set -eu
  export SRC_DIR="$PWD/work/read-qwen38-flash-next-q4-width-fixed"
  export BUILD_DIR="$PWD/build/read-qwen38-flash-next-q4-width-fixed"
  native/build/prepare --out "$SRC_DIR" gufo-rx4 muse
  bash experiments/read-ahead/apply.sh "$SRC_DIR/gufo-rx4" gufo
  bash experiments/read-ahead/apply.sh "$SRC_DIR/gufo-rx4" payload
  bash experiments/read-ahead/apply.sh "$SRC_DIR/gufo-rx4" price
  bash tools/build.sh gufo-rx4
)
~~~

Set `ROOT` and `RAIL` and follow the [two-host setup](../../docs/RUN.md) for Gufo. Preview the command on each host. Use `rank0` on A and `rank1` on B. To start, append `--run` on A first, then on B.

~~~bash
ROLE=rank0  # rank1 on B
native/build/launch qwen38-flash-next-q4 "$ROLE" --root "$ROOT" --rail "$RAIL" \
  --build "$PWD/build/read-qwen38-flash-next-q4-width-fixed" --read-ahead width-fixed
~~~

The launcher adds these settings to the original preset on both hosts.

~~~text
GUFO_MS_TP_COVER=1
GUFO_MS_TP_WARM_MB=6
STRIX_DFLASH_COST=41
STRIX_HINT_STEP=4
~~~

</details>
<!-- /profile -->

## Accelerated build

<!-- accelerated-source -->
**[Build the accelerated profile](../../experiments/verified-drafts/README.md#prepare-the-accelerated-engines)** · `qwen-quality-pair` · [Patch order and checksums](../../experiments/verified-drafts/profiles.json)

In the build guide, set `profile=qwen-quality-pair` on both hosts. To verify the patch files locally before you build, run `native/build/prepare --profile qwen-quality-pair --check` from the repository root.

[Final C++ patch](../../experiments/edit-cursor/flash-q4.patch) · [Edit prediction](../../experiments/edit-cursor/README.md) · [56 paired requests](../../experiments/edit-cursor/results/flash-q4.json) · [First draft patch](../../experiments/verified-drafts/flash-q4.patch)

[Original engine versus the full profile](../../experiments/engine-pairs/README.md) · [Paired timing data](../../experiments/engine-pairs/results/flash-q4.json)
<!-- /accelerated-source -->

[Patch](../../engines/gufo/engine.patch)

<details>
<summary>Related experiments on this model</summary>

[Prefix reuse test](../../experiments/dialogue/) · 2 GiB of RAM cache per process in the comparison. See the first visible text, total time and correction checks.

[Branch switching with C++](../../experiments/dialogue/README.md#flash-next-with-2-gib) · Add `--defer-short-turns` to the full `qwen-quality-pair` recipe. Use `--read-ahead width-fixed --branch-cache 2` on both hosts. The [measurement file](../../experiments/dialogue/switches/flash-q4.json) includes the same-cache comparison.

[C++ expert row loader and timing data](../../experiments/fast-start/)

</details>

## Earlier measurements

<details>
<summary>Original preset and per-prompt chart</summary>

**74.62 tok/s on two systems**　/　See [one-host control](#single-station-control)　/　262,144 context

[Decode rates by prompt for Qwen3.8 Flash Next](../../assets/qwen38-flash-next-q4.svg)

The fastest prompt was **Rust · CSV parser** at 121.67 tok/s. The slowest was **RU · weather** at 57.82 tok/s.

</details>

## What changed

### Q4 expert sharding with overlapping decode work

This is the four-shard UD-Q4_K_XL build of Flash Next. Both stations hold the same source files. Each rank runs its part of the tensor-parallel decode and participates in the same verification schedule.

| Part of the engine | Implementation |
| :-- | :-- |
| [Four receive windows](../../engines/gufo/rx4.patch#L19) | This profile uses the RX4 transport on **both** ranks. It can post a receive one operation earlier after checking completion. Build `gufo-rx4` separately. |
| [Rank scheduling](../../engines/gufo/engine.patch#L5697) | `GUFO_MS_TP_OVERLAP=1` fixes the overlap policy across both ranks. |
| [Priming](../../engines/gufo/engine.patch#L5741) | `GUFO_MS_TP_PRIME=1` gates the priming path in the executor. |
| [Candidate screening](../../engines/gufo/engine.patch#L6375) | `GUFO_MS_TP_SCREEN` and `GUFO_MS_TP_SCREEN34` select the two-rank candidate path. |
| [Communication](../../engines/gufo/engine.patch#L14368) | `GUFO_MS_TP_PIN=1` requests CPU affinity for communication. The communicator uses it only on a compatible last-level cache topology. |

This checkpoint loads its own Q4 shards. The Q2 auxiliary conversion does not apply. Both Flash Next profiles use the same DFlash2 Q4_K_M weights.

## Measurement details

The table compares the original pair with the newly measured single-host control. The current pair is [at the top](#current-two-gpu-api).

| Hardware | Median tok/s | Pooled tok/s | Median TTFT | Standard / 24 | Thinking / 24 |
| :-- | --: | --: | --: | --: | --: |
| Single | 56.83 | 59.04 | 229 ms | 15 | 23 |
| Original pair | 74.62 | 77.45 | 182 ms | 15 | 23 |

[Raw measurements](measurements.json) cover 20 sequential 320-token generations per configuration. The two sets of 24 strict checks use separate prompts. The comparison measures the whole configuration. Individual patches have no isolated gain assigned here.

**Near the context limit.** A separate input with 260,842 tokens produced 320 output tokens at 70.02 tok/s. This checks capacity and decode speed. Accuracy across the whole window requires its own test.

## Single-station control

The [one-host rows](measurements.json) use the same four UD-Q4_K_XL shards, Q4_K_M draft, 262,144-token context and 320-token output budget as the pair. We checked all five file digests and used the original Gufo RX4 executable with tensor parallelism off. Both machines contribute to one stream in the paired run. The two configurations were measured at different times.

On one host, the model passed all four smoke checks and scored 15/24 with reasoning off and 23/24 with reasoning on. All 48 verdicts agreed with the original pair. We sent one warm-up followed by the same ten prompts in forward and reverse order. The decode rate excludes the first token. The standalone command below uses the public model name and a loopback port. Use the original build from [Reproduce](#reproduce) for this control.

~~~bash
export MODEL=qwen38-flash-next-q4
native/build/weights verify "$MODEL" "$ROOT"
bin="$PWD/build/gufo-rx4"
export HIP_VISIBLE_DEVICES=0 HF_HUB_OFFLINE=1
export LD_LIBRARY_PATH="$bin:$PWD/build:${ROCM_PATH:-/opt/rocm}/lib"
"$bin/gufo" serve llm --host 127.0.0.1 --port 8080 \
  --served-model-name "$MODEL" --sessions 1 --max-request-bytes 33554432 \
  --context 262144 --cache-ram-bytes off --speculative dflash2 --log-progress \
  --model "$ROOT/large/quality/UD-Q4_K_XL/Qwen3.8-Flash-Next-UD-Q4_K_XL-00001-of-00004.gguf" \
  --dflash-model "$ROOT/large/dflash38/Qwen3.8-Flash-Next-DFlash2-Q4_K_M.gguf"
~~~

Use a second terminal for the client. Each output file must be new.

~~~bash
for suite in speed smoke quality
do
  native/build/bench --model qwen38-flash-next-q4 --family qwen \
    --port 8080 --suite "$suite" --digests --out "single-q4-$suite.jsonl"
done
~~~

Stop the single-host process before testing the pair.

## Reproduce

The commands below run the original preset. For the tuned variant, use the [profile and build instructions](#matched-engine-tests).

| Input | Source revision | Files |
| :-- | :-- | --: |
| model | [unsloth/Qwen3.8-Flash-Next-GGUF @ d9620119](https://huggingface.co/unsloth/Qwen3.8-Flash-Next-GGUF/tree/d96201194f103c906994f283f504209dc8d2a10c) | 4 |
| draft | [incoai/Qwen3.8-Flash-Next-DFlash2-GGUF @ d56d2e82](https://huggingface.co/incoai/Qwen3.8-Flash-Next-DFlash2-GGUF/tree/d56d2e82bb0073892a57fe3100177cb078630b94) | 1 |

From the repository root, prepare each engine once per host. Skip the first lines for trees you already prepared. The [weight guide](../../docs/WEIGHTS.md) describes the additional conversion steps.

```sh
native/build/prepare gufo-rx4 muse
bash tools/build.sh gufo-rx4
```

On each station, set `ROOT` to an owner-only directory outside the clone. Review the pinned download commands, fetch those files, then check every input.

```bash
export MODEL=qwen38-flash-next-q4
export ROOT="$HOME/strix-data"
native/build/weights plan "$MODEL" "$ROOT"
# After fetching the files
native/build/weights verify "$MODEL" "$ROOT"
```

Follow the [two-host launch guide](../../docs/RUN.md) for the transport setup and role order. The launcher reads [preset.json](preset.json). Once the server is ready on A, run this check there.

```sh
native/build/bench --model qwen38-flash-next-q4 --family qwen --port 8080 --suite speed --out qwen38-flash-next-q4.jsonl
```
