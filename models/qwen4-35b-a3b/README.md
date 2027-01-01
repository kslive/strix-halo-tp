# Qwen4-35B-A3B · UD-Q4_K_XL

**[Home](../../README.md) · [Models](../../MODELS.md) · [Setup](../../docs/README.md) · [C++ & HIP](../../PATCHES.md) · [Results](../../RESULTS.md)**

[Public rebuild](#public-rebuild) · [What changed](#what-changed) · [Measurement details](#measurement-details) · [Client-side streaming](#client-side-streaming) · [Reproduce](#reproduce) · [Polling the peer's ready flag](#polling-the-peers-ready-flag)

[Build `qwen4-gufo-pair`](#accelerated-build) · [Preset](preset.json) · [Weights](weights.json) · [Connect the hosts](../../docs/RUN.md)

<!-- profile -->
## Current two-GPU API

**123.84 tok/s median** · 130.85 pooled · 67 ms to first token · 1M context

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/api-qwen4-35b-a3b-small-vece9ddc10e60.svg">
  <img alt="Earlier and current two-GPU API decode rates by prompt" src="../../assets/api-qwen4-35b-a3b-vc25c60caaf54.svg">
</picture>

The same ten prompts were run at two different times. Each answer has 320 tokens. Across all 20 requests, median decode went from **121.67** to **123.84 tok/s**. The current API generated tokens faster on 17 of 20 requests. Adding up the time from each request to its last token gives 51.98 s for the earlier run and 50.15 s for the current run.

The current profile passed 6/24 graded tasks with reasoning off and 21/24 with reasoning on. To estimate the tuning effect, use the matched engine tests below. They check the output of each response.

[Current API measurements](../../experiments/verified-drafts/api/qwen4-35b-a3b.json) · [Procedure and patch](../../experiments/verified-drafts/api/). The same model ran on the installed binaries through a loopback endpoint. The engine experiments below retain their original timings.

### Matched engine tests

We compared `line8` with `base` using both hosts for one response. We ran each set once in each order. Throughput pools tokens and time after the first token. First-token times are medians.

| Test | Pooled tok/s before → after | First token, ms | Change | Faster prompts | Matched responses |
| :-- | --: | --: | --: | --: | --: |
| Tuning · 320 tokens | 127.88 → 132.05 | 119.7 → 119.2 | +3.26% | 9/10 | 20/20 |
| Long · up to 2,048 | 147.36 → 150.34 | 136.7 → 137.2 | +2.02% | 8/10 | 20/20 |
| Other prompts · fresh | 136.84 → 138.42 | 139.0 → 141.4 | +1.15% | 9/12 | 24/24 |
| Other prompts · mixed | 137.66 → 137.09 | 144.4 → 144.6 | -0.42% | 7/12 | 24/24 |

We count a prompt as faster if its two responses together improved. A match requires the same output digest, token count and stop reason. The other prompts were held out during tuning and used a 1,024-token limit. Both fresh runs started after a reload and warm-up. In the mixed test, the forward pass followed a longer workload.

**Answer checks** · 3/4 basic checks, 6/24 with reasoning off and 21/24 with reasoning on. Across all 52 checks, 52 verdicts and 52 outputs matched the control.

Serving profile · `--read-ahead line8` · [Engine change](../../experiments/read-ahead/payload/) · [Settings](../../experiments/read-ahead/profiles.json) · [Build and launch](../../experiments/read-ahead/METHOD.md) · [Results and controls](../../experiments/read-ahead/)

<details>
<summary>Reproduce the read-ahead test on both hosts</summary>

For the standard accelerated build, use [the full patch set](#accelerated-build). These commands reproduce only the earlier read-ahead comparison.

Start in the repository root with the [native tools](../../docs/BUILD.md) and [verified weights](../../docs/WEIGHTS.md). Use fresh directories for this build. The source preparation step checks the original engine patches first.

~~~bash
(
  set -eu
  export SRC_DIR="$PWD/work/read-qwen4-35b-a3b-line8"
  export BUILD_DIR="$PWD/build/read-qwen4-35b-a3b-line8"
  native/build/prepare --out "$SRC_DIR" gufo-rx4 muse
  bash experiments/read-ahead/apply.sh "$SRC_DIR/gufo-rx4" gufo
  bash experiments/read-ahead/apply.sh "$SRC_DIR/gufo-rx4" payload
  bash tools/build.sh gufo-rx4
)
~~~

Set `ROOT` and `RAIL` and follow the [two-host setup](../../docs/RUN.md) for Gufo. Preview the command on each host. Use `rank0` on A and `rank1` on B. To start, append `--run` on A first, then on B.

~~~bash
ROLE=rank0  # rank1 on B
native/build/launch qwen4-35b-a3b "$ROLE" --root "$ROOT" --rail "$RAIL" \
  --build "$PWD/build/read-qwen4-35b-a3b-line8" --read-ahead line8
~~~

The launcher adds these settings to the original preset on both hosts.

~~~text
GUFO_MS_TP_WARM_MB=8
STRIX_HINT_STEP=4
~~~

</details>
<!-- /profile -->

## Accelerated build

<!-- accelerated-source -->
**[Build the accelerated profile](../../experiments/verified-drafts/README.md#prepare-the-accelerated-engines)** · `qwen4-gufo-pair` · [Patch order and checksums](../../experiments/verified-drafts/profiles.json)

In the build guide, set `profile=qwen4-gufo-pair` on both hosts. To verify the patch files locally before you build, run `native/build/prepare --profile qwen4-gufo-pair --check` from the repository root.

[Final C++ patch](../../experiments/edit-cursor/a3b.patch) · [Edit prediction](../../experiments/edit-cursor/README.md) · [56 paired requests](../../experiments/edit-cursor/results/a3b.json) · [First draft patch](../../experiments/verified-drafts/qwen.patch)

[Original engine versus the full profile](../../experiments/engine-pairs/README.md) · [Paired timing data](../../experiments/engine-pairs/results/a3b.json)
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

**121.67 tok/s on two systems**　/　101.32 on one　/　**+20.09%**　/　1,048,576 context

[Decode rates by prompt for Qwen4-35B-A3B](../../assets/qwen4-35b-a3b.svg)

The fastest prompt was **Rust · CSV parser** at 201.77 tok/s. The slowest was **RU · railways** at 85.10 tok/s. The largest relative improvement was on **EN · short story** (79.59 → 106.78 tok/s).

</details>

## Public rebuild

We built the RX4 binary from the pinned upstream tree and both diffs, then used the launcher and preset from the public checkout at `61dd294` on two stations. The coordinator ran the public benchmark client. Both nodes ran the same binary. This test used the existing authenticated tunnel on the private pair for control traffic. The payload went over RDMA. The SSH alternative in the launch guide was outside this test.

| Matched set | First pair run | Public rebuild |
| :-- | --: | --: |
| 20 × 320 token median | **121.67 tok/s** | **118.43 tok/s** |
| Pooled decode rate | 126.06 tok/s | 125.84 tok/s |
| Median first token | 67 ms | 76 ms |
| Strict answers, standard | 6/24 | 6/24 |
| Strict answers, thinking | 21/24 | 21/24 |

Every one of the 48 verdicts agreed. All 20 response character counts matched. The public client discards completions, so this check cannot establish byte-for-byte identity. Both runs passed the tool, JSON and key-sorting controls and missed the standard arithmetic control. All 20 speed samples reached the 320-token limit with visible content.

[75 numerical request records](rebuild.json) · [C++ verification](../../native/src/baselines.cpp)

```sh
native/build/report qwen4-35b-a3b rebuild
```

## What changed

### Split draft head and a second draft for tool calls

The two ranks each work on a slice of the draft output head. For eligible greedy requests they share the selected candidates. The tool path can attach a second draft with the feature layout the engine expects.

[![Both ranks run the draft, project different vocabulary rows, and merge candidates.](../../assets/dflash2-head.svg)](../../engines/gufo/engine.patch#L2370)

With `GUFO_MS_TP_DRAFT_HEAD=replicate`, each rank [runs the draft body](../../engines/gufo/engine.patch#L2370) on its own. For a full 248,320-row vocabulary, each rank [scores 124,160 rows](../../engines/gufo/engine.patch#L2380). Rank 1 sends its shortlist and hidden states. Rank 0 [checks the states and merges the candidates](../../engines/gufo/engine.patch#L2511). The target model still verifies proposed tokens. Sampling and constrained requests [skip this path](../../engines/gufo/engine.patch#L3306).

| Part of the engine | Implementation |
| :-- | :-- |
| [Four receive windows](../../engines/gufo/rx4.patch#L19) | This profile uses the RX4 transport on **both** ranks. It can post a receive one operation earlier after checking completion. Build `gufo-rx4` separately. |
| [Vocabulary projection](../../engines/gufo/engine.patch#L3306) | `GUFO_MS_TP_DRAFT_HEAD=replicate` enables the paired shortlist path for the draft head. The eligibility check excludes sampled and constrained requests. |
| [Verification width](../../engines/gufo/engine.patch#L3366) | `GUFO_MS_TP_TABLE=0r` chooses a prefix length from the estimated verification cost and acceptance rate. A longer draft can waste work on a rejected suffix. |
| [Narrow matrix products](../../engines/gufo/engine.patch#L10566) | `GUFO_MS_TP_NARROW=55aaaaaa1aaaaaaa` selects narrow kernels for eligible Q5_K and Q6_K submatrices in this mixed quantization. |
| [Tool calling](../../engines/gufo/engine.patch#L2718) | `GUFO_MS_TP_TOOL42` attaches the DBlaze FT helper in addition to the general DFlash2 draft. This feature is specific to the standard 35B preset. The fixed speed set does not include tool calls. |

Keep the standard and Uncensored checkpoints in different directories. Their shard names are identical. Pin both the checkpoint revision and the drafter.

## Measurement details

These measurements describe the original run. The current API result is [at the top](#current-two-gpu-api).

| Hardware | Median tok/s | Pooled tok/s | Median TTFT | Standard / 24 | Thinking / 24 |
| :-- | --: | --: | --: | --: | --: |
| Single | 101.32 | 106.11 | 50 ms | 8 | 23 |
| Pair | 121.67 | 126.06 | 67 ms | 6 | 21 |

[Raw measurements](measurements.json) cover 20 sequential 320-token generations per configuration. The two sets of 24 strict checks use separate prompts. The comparison measures the whole configuration. Individual patches have no isolated gain assigned here.

**Variable-length tasks.** Ten additional prompts produced 411–1181 tokens across the two runs. Their median changed from 173.50 to 208.49 tok/s. These timings are excluded from the fixed-length table. The pair lost 2 standard exact-match checks.

**Near the context limit.** A separate input with 1,045,294 tokens produced 320 output tokens at 89.58 tok/s. This checks capacity and decode speed. Accuracy across the whole window requires its own test.

The [optional verifier experiment](../../experiments/gufo-width/) compares two alternative cost models with the same control on both Qwen4 variants. It includes the source patch, six initial runs and a second Uncensored comparison. The median advantage of policy 100 fell from 1.58% to 0.13% on repeat.

We tested two independent changes to the compiled GPU kernels. [Changing the distribution of work](../../experiments/gufo-cover/) gained 1.48% with 20 reader blocks. [Grouping matrix rows](../../experiments/q8-rows/) gained 0.69% across 20 short answers. These two experiments use separate controls. For the serving profile, see [Current two-GPU API](#current-two-gpu-api).

![GPU kernel changes and pooled speed by variant](../../assets/qwen4-kernels.svg)

The [prefetch experiment](../../experiments/gufo-prefetch/) isolates six changes to the side stream. A 2 MiB cap moved pooled speed from **125.32 to 125.45 tok/s** and won only nine of twenty comparisons. This sweep used a separately compiled test binary. The standard preset retains the original policy.

## Client-side streaming

The [stream-language comparison](../../experiments/stream-languages/) used four real responses from this model. Checking markers and boundaries in a replay took **683.04 µs in Python, 20.86 µs in C++ and 49.55 µs in Rust** per 320-token response. All 20 visible answers matched across the tested paths.

## Reproduce

The commands below run the original preset. For the tuned variant, use the [profile and build instructions](#matched-engine-tests).

| Input | Source revision | Files |
| :-- | :-- | --: |
| model | [unsloth/Qwen4-35B-A3B-GGUF @ 85a51187](https://huggingface.co/unsloth/Qwen4-35B-A3B-GGUF/tree/85a51187d937d87d799be9a10fa30732ee31432c) | 2 |
| draft | [gufo-org/Qwen4-35B-A3B-DFlash2-GGUF @ 66d7eb47](https://huggingface.co/gufo-org/Qwen4-35B-A3B-DFlash2-GGUF/tree/66d7eb473e4a26ce6331e7cf78a2551b439e341a) | 1 |
| tool draft | [nxtlvltech/DBlaze-FT-Qwen4-35B-A3B @ 4f54d2e6](https://huggingface.co/nxtlvltech/DBlaze-FT-Qwen4-35B-A3B/tree/4f54d2e66098c7875f8a507e6e45e29dc35318e8) | 1 |

From the repository root, prepare each engine once per host. Skip the first lines for trees you already prepared. The [weight guide](../../docs/WEIGHTS.md) describes the additional conversion steps.

```sh
native/build/prepare gufo-rx4 muse
bash tools/build.sh gufo-rx4
```

On each station, set `ROOT` to an owner-only directory outside the clone. Review the pinned download commands, fetch those files, then check every input.

```bash
export MODEL=qwen4-35b-a3b
export ROOT="$HOME/strix-data"
native/build/weights plan "$MODEL" "$ROOT"
# After fetching the files
native/build/weights verify "$MODEL" "$ROOT"
```

Prepare the tool draft with [derive dblaze](../../native/src/derive.cpp). See [DBlaze instructions](../../docs/WEIGHTS.md#qwen4-tool-draft).

Follow the [two-host launch guide](../../docs/RUN.md) for the transport setup and role order. The launcher reads [preset.json](preset.json). Once the server is ready on A, run this check there.

```sh
native/build/bench --model qwen4-35b-a3b --family qwen --port 8080 --suite speed --out qwen4-35b-a3b.jsonl
```

## Polling the peer's ready flag

[The RDMA experiment](../../experiments/rdma-ready/) compares acquire probes in C++ and Rust, clock reads and CPU yields. C++ ran at 125.84 and 123.66 tok/s. Rust ran at 123.95 and 125.51. The three controls ran at 123.68, 124.84 and 123.81. The ranking reversed in the repeat. The deployed setting stays at mode 0.
