# GLM-5.4 · Parallel weight upload

**[Русский](README.ru.md) · [Home](../../README.md) · [Experiments](../../LAB.md) · [Archive](../../ARCHIVE.md) · [Models](../../MODELS.md)**

[Measurements](#measurements) · [Comparing the same 72 requests](#comparing-the-same-72-requests) · [Short requests and DFlash2](#short-requests-and-dflash2) · [Reproduction](#reproduction)

**Archived configuration.** See the [earlier measurements and limits](../../ARCHIVE.md).

[Run GLM-5.4](../../models/glm54-pair/) · [Engine patch](../../engines/llama-glm/engine.patch)

The original coordinator waited for each upload before continuing. Two [reader threads](whole_tensor.hpp) now prepare complete tensors from the same files on A. Each [transfer](paired_upload.hpp) can submit disjoint parts of the same rows to two independent GPU queues. The input stays live until both submissions return. The second machine needs no checkpoint files.

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/glm-start-small-v6bf64f8eabc7.svg">
  <img alt="GLM-5.4 startup time with the original and parallel loaders" src="../../assets/glm-start-v7b98f4ff84e4.svg" width="100%">
</picture>

## Measurements

The timer starts just before the two-host preflight and stops when the HTTP server lists the requested model. Both GPU processes and the coordinator restart every time. The test polls about once per second and records tenths of a second. Neither OS caches nor driver caches are flushed. Fresh processes can reuse those caches.

Each target has four original/paired comparisons. The original process runs first in pairs 1 and 4, second in pairs 2 and 3. Both modes use a 32,768-token context, Q8_0 KV, microbatch 128, one slot, no draft and no server response cache. After opening the server we send one warm-up and three temperature-zero requests (tool call, schema and capitalization). All three response fingerprints must match within and across pairs. The table gives medians and ranges. Percentage changes in the chart compare medians.

<!-- launch-data -->
| Target | Original, s | Paired upload, s | Seconds saved per pair | Faster |
| :-- | --: | --: | --: | --: |
| Compact IQ1M | 180.00 (179.2–180.3) | 110.30 (109.4–111.4) | 69.60 (68.2–70.7) | 4/4 |
| LoopAware IQ2 | 218.00 (216.8–220.0) | 133.60 (133.1–133.9) | 84.50 (83.4–86.2) | 4/4 |

### Four 320-token answers in a separate run

| Target | Original, tok/s | Paired upload, tok/s | Passed on both | Equal answers |
| :-- | --: | --: | --: | --: |
| Compact IQ1M | 9.036 | 9.052 | 4/7 | 11/11 |
| LoopAware IQ2 | 7.577 | 7.574 | 6/7 | 11/11 |

### Byte comparisons outside the timed runs

| Target | Re-read from disk, bytes | Dual uploads | Read back per GPU, bytes |
| :-- | --: | --: | --: |
| Compact IQ1M | 173952774920 | 468 | 84863877120 |
| LoopAware IQ2 | 213822948104 | 693 | 105128263680 |
<!-- /launch-data -->

Each speed probe uses four outputs of 320 tokens at temperature zero and seven additional graded requests. We take the median of 319 divided by the time between the first and last token in each stream. Only the four long outputs enter the speed calculation. The separate API chart uses the full suite. Equal answers include the original mistakes.

The disk audit compares 1,500 tensors with independent aligned reads. It excludes GGUF metadata, padding and the CPU embedding. The GPU audit downloads every split submitted in parallel and compares it with the original rows. Other writes follow the serial path. These checks are outside the timed runs.

[Raw timings and fingerprints](starts.json) · [C++ checks and tables](startup.hpp) · [Chart code](chart.hpp)

## Comparing the same 72 requests

Both runs use identical weights on the same pair of hosts. Each starts a new process and uses temperature zero. We exclude startup and a separate warm-up.

<!-- api-pair -->
**LoopAware IQ2 · 32768 tokens**

| Upload · mode · tiles · exchange · edits | Microbatch | Draft | API tok/s | First token, s | 20 answers, s |
|:--|--:|--:|--:|--:|--:|
| original · base · off · default | 128 | 0 | 7.55 | 2.88 | 903.51 |
| paired · range · off · frames · sampled | 2048 | 3 | 10.31 | 2.76 | 658.60 |

Median decode change **+36.51%**. Faster in 20 of 20 comparisons. Matching output including tool calls in 47/72, on graded cases in 47/52. Reasoning hashes matched in 65/72, including empty traces.

| Upload | Format and tools | Direct | Thinking | Cached tokens |
|:--|--:|--:|--:|--:|
| original | 4/4 | 13/24 | 23/24 | 0 |
| paired | 4/4 | 13/24 | 22/24 | 0 |

Passes lost (1) · `think_spot_12`

New passes (0) · —

Cached token counts differed in 0 of 72 pairs.

**New code and prose**

| Workload | Answers | Before, tok/s | After, tok/s | After min–max | First token, s | Last token, s | Repeat matches |
|:--|--:|--:|--:|--:|--:|--:|--:|
| New code | 8 | 7.55 | 12.69 | 11.96–14.34 | 2.76 | 27.85 | 0/4 |
| English prose | 8 | 7.55 | 9.82 | 7.66–10.63 | 2.73 | 35.16 | 0/4 |
| Russian prose | 4 | 7.56 | 9.18 | 8.55–9.86 | 3.04 | 37.87 | 0/2 |

Rates and times are medians. Both times use the optimized run and start at the request. Repeat matches count prompts with identical output hashes in the two passes of the optimized run. New code covers Python, TypeScript, Go and Rust. File edits have a separate benchmark.
<!-- /api-pair -->

Decode rate and time to first token are medians over 20 streams of 320 tokens. The total sums the time to the last token of each stream. The output hash covers visible text plus tool names and arguments. We check output agreement on open prompts and grade a separate 52 cases. We compare reasoning hashes separately. Two runs measure the combined effect of these settings for this workload.

Run `--suite api` in each mode. The median covers ten 320-token prompts in forward and reverse order. A separate set of 52 cases checks correctness.

The first column lists `--glm54-upload`, `--glm54-mode`, `--glm54-tiles`, `--glm54-exchange` and, when present, `--glm54-edit`. The table lists `--glm54-ubatch` and `--glm54-draft` separately. For `original`, use the control build with the default exchange, drafting off and edits off. For `sampled`, build the [edit patch](../verified-edits/) on A. The [chart run commands](../../models/glm54-pair/) reproduce the second row.

[Original](reference.json) · [Main chart run](../../models/glm54-pair/measurements.json) · [C++ comparison](matched.hpp)

### How stable are the grades?

The first 52 checks scored 40 and 39. The difference was a divisibility question with reasoning enabled. We ran 36 additional requests per mode from a fresh server at temperature 0, with no cached tokens. Both modes missed the same two questions in the reversed set.

| Upload | Reasoning in reverse | Direct repeats | Reasoning repeats | 36 requests, s |
|:--|--:|--:|--:|--:|
| original | 22/24 | 4/4 | 2/7 | 195.58 |
| paired | 22/24 | 4/4 | 1/7 | 142.10 |

The second column covers 24 reasoning questions. The next two columns cover a single question. One of its seven reasoning attempts is already in the first 24. The 12 remaining calls include two neighbouring questions. Repeated answers varied even without the patch. This small test does not establish accuracy parity or isolate the effect of any one change.

To repeat, restart each preset and run the [same client](../../native/cli/draft-probe.cpp) on the coordinator from the project root. The first call is a warm-up.

~~~bash
cmake --build native/build --target draft-probe check_glm_replays
native/build/check_glm_replays
native/build/draft-probe 8080 glm54-pair glm 78 $(cat experiments/paired-upload/replay.txt)
~~~

[Requests](replay.txt) · [Timings and hashes](replay.json) · [C++ verification](../../native/tests/check_glm_replays.cpp)

## Short requests and DFlash2

Every setting used the same requests at temperature zero. We started a fresh process for each setting and excluded startup and a separate warm-up. These are single runs. The main README chart uses a longer series.

<!-- short-draft -->
| Weights | Mode | Draft | API tok/s | First token, s | 11 requests, s | Accepted | Passed | Lost / gained | Identical |
|:--|:--|--:|--:|--:|--:|--:|--:|--:|--:|
| IQ1M | original | 0 | 9.04 | 2.54 | 182.73 | — | 4/7 | 0 / 0 | 11/11 |
| IQ1M | base | 0 | 9.05 | 2.70 | 183.13 | — | 4/7 | 0 / 0 | 11/11 |
| IQ1M | join | 0 | 9.06 | 2.63 | 183.04 | — | 4/7 | 0 / 0 | 11/11 |
| IQ1M | range | 0 | 9.26 | 2.64 | 179.99 | — | 4/7 | 0 / 0 | 11/11 |
| IQ1M | range | 2 | 12.81 | 2.79 | 142.08 | 702/1143 | 4/7 | 0 / 0 | 7/11 |
| IQ1M | range | 3 | 13.65 | 2.79 | 138.66 | 806/1403 | 4/7 | 0 / 0 | 7/11 |
| IQ1M | range | 4 | 12.20 | 2.85 | 151.84 | 821/1810 | 4/7 | 0 / 0 | 6/11 |
| IQ1M | range | 7 | 10.07 | 2.92 | 186.81 | 865/2839 | 4/7 | 0 / 0 | 7/11 |
| IQ2 | original | 0 | 7.58 | 2.81 | 212.41 | — | 6/7 | 0 / 0 | 11/11 |
| IQ2 | base | 0 | 7.57 | 2.79 | 212.33 | — | 6/7 | 0 / 0 | 11/11 |
| IQ2 | range | 2 | 11.93 | 2.93 | 151.85 | 745/1057 | 6/7 | 0 / 0 | 7/11 |
| IQ2 | range | 3 | 12.12 | 2.94 | 151.85 | 811/1392 | 6/7 | 0 / 0 | 7/11 |
| IQ2 | range | 4 | 11.11 | 3.02 | 164.63 | 853/1683 | 6/7 | 0 / 0 | 7/11 |
<!-- /short-draft -->

Four 320-token streams give the median rates and time to first token. The same four streams supply the accepted and proposed token counts. Seven further requests have grades. Identical counts include mistakes across all 11 requests. We compare text and reasoning fingerprints, calls, counts, grades and stop reasons against the original run on the same weights. Lost and gained count changes on the seven graded requests. These checks do not grade the four open-ended answers.

The original runs disable read-ahead, paired transfer and graph optimizations. For the other rows use `--glm54-upload paired` and set `--glm54-mode` to the mode shown. Draft specifies `--glm54-draft`. Zero disables drafting. With drafting enabled, the target model verifies proposed tokens. A different batch shape can change rounding and the output sequence. Matching scores alone cannot establish equivalence.

[Measurements](probes.json) · [C++ calculations](trials.hpp)

### When multiple positions select the same expert

For Compact IQ1M with three DFlash2 proposals, the shaders can pair positions that select the same expert and reuse its weights. We ran two comparisons, reversing the order in the second. The first row is the baseline from the table above. Each of the remaining runs loaded the model again.

<!-- group-check -->
| Run | Mode | tok/s | First token, s | 11 requests, s | Passed |
|--:|:--|--:|--:|--:|--:|
| 1 | Control | 13.646 | 2.788 | 138.657 | 4/7 |
| 2 | Grouped | 13.843 | 2.782 | 137.391 | 4/7 |
| 3 | Grouped | 13.874 | 2.814 | 137.145 | 4/7 |
| 4 | Control | 13.712 | 2.781 | 138.373 | 4/7 |

Total time changed by -0.90%. All 11 outputs matched across the four runs. Two pairs provide a preliminary estimate.
<!-- /group-check -->

Use `--glm54-routes group` in both RPC launch commands for the grouped runs and `--glm54-routes off` for the controls. Keep `--glm54-set iq1-m --glm54-mode range --glm54-upload paired --glm54-draft 3 --glm54-context 32768 --glm54-ubatch 128 --glm54-kv q8_0` on the coordinator. Run `--suite glm54-probe` after each restart. These measurements cover IQ1M on a short test suite. The main chart uses a separate workload.

[Four runs](routing.json) · [Vulkan implementation](../../engines/llama-glm-gpu/engine.patch)

### Paired IQ2_XS reads

For LoopAware IQ2 we tried a narrower GPU kernel. It scans the top eight expert IDs for two to four positions during verification. Where two positions select the same expert, a single workgroup decodes a weight block once and accumulates both dot products. The kernel is limited to IQ2_XS gate and up projections with 6144 inputs and 1024 outputs on a shard. Unsupported shapes use the normal path.

<!-- twins-check -->
| Run | Mode | tok/s | First token, s | 11 requests, s | Passed |
|--:|:--|--:|--:|--:|--:|
| 1 | Control | 12.122 | 2.935 | 151.850 | 6/7 |
| 2 | Grouped | 12.233 | 2.937 | 150.475 | 6/7 |
| 3 | Grouped | 12.226 | 2.946 | 150.164 | 6/7 |
| 4 | Control | 12.072 | 2.941 | 151.771 | 6/7 |

Total time changed by -0.98%. All 11 outputs matched across the four runs. Two pairs provide a preliminary estimate.
<!-- /twins-check -->

The first control is the three-token IQ2 run above. The other three runs each started with a fresh load. These measurements isolate the decode path at microbatch 128. The main chart has its own test set. This optional patch is separate from the default engine. For the grouped runs start from a separate prepared GPU source tree on each host and build in a separate directory. Run these commands from the repository root.

```bash
c++ -O2 -std=c++17 -Wall -Wextra -Werror experiments/paired-upload/check_twins.cpp -o native/build/check-twins
native/build/check-twins
git -C work/llama-glm-gpu apply --check --whitespace=error "$PWD/experiments/paired-upload/twins.patch"
git -C work/llama-glm-gpu apply --whitespace=error "$PWD/experiments/paired-upload/twins.patch"
BUILD_DIR="$PWD/build-twins" tools/build.sh llama-glm-gpu
```

For both RPC processes use the patched GPU build with `--glm54-routes twins`. The control uses the standard build with `--glm54-routes off`. Keep the coordinator unchanged and run `--suite glm54-probe` for each trial, with the following coordinator flags.

```bash
--glm54-set loop-iq2 --glm54-mode range --glm54-upload paired --glm54-draft 3 \
  --glm54-context 32768 --glm54-ubatch 128 --glm54-kv q8_0
```

[Four runs](twins.json) · [C++ and GLSL](twins.patch) · [Index check](check_twins.cpp)

## Reproduction

Build the [standard profile](../../models/glm54-pair/) on both machines. For the original coordinator, prepare a second source tree on A and reverse just [the upload change](loading.patch). The GPU libraries are the same in both runs.

~~~bash
native/build/prepare --out work/control llama-glm llama-glm-gpu
git -C work/control/llama-glm apply --reverse --check "$PWD/experiments/paired-upload/loading.patch"
git -C work/control/llama-glm apply --reverse "$PWD/experiments/paired-upload/loading.patch"
SRC_DIR="$PWD/work/control" BUILD_DIR="$PWD/build/control" bash tools/build.sh llama-glm
~~~

Use the RPC commands in the model guide. On A use its HTTP command with these options. Start with a fresh process for each setting. Use the same target in both commands. The intermediate serial option uses read-ahead only.

~~~bash
common=(--glm54-mode base --glm54-draft 0 --glm54-context 32768 --glm54-ubatch 128 --glm54-kv q8_0)
# iq1-m | loop-iq2
SET=iq1-m
native/build/launch glm54-pair http "${pair[@]}" --glm54-set "$SET" "${common[@]}" --glm54-upload original --build "$PWD/build/control" --run
# Next run
native/build/launch glm54-pair http "${pair[@]}" --glm54-set "$SET" "${common[@]}" --glm54-upload paired --run
~~~

Run the boot checks or the four speed prompts and seven checks on the active HTTP port. Each command includes its own warm-up. Use a fresh process for each series.

~~~bash
native/build/bench --model glm54-pair --family glm --port 8080 --suite glm54-boot --out boot.jsonl
native/build/bench --model glm54-pair --family glm --port 8080 --suite glm54-probe --out speed.jsonl
~~~

Run `ctest --test-dir native/build -R 'check_(whole_tensor|paired_upload|glm_starts)' --output-on-failure` to verify the split logic, error paths, headers, timings and chart inputs. Rebuild the figures with `native/build/pages --write`.
