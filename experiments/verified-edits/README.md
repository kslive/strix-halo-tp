# GLM-5.4 · Verified edits

**[Русский](README.ru.md) · [Home](../../README.md) · [Experiments](../../LAB.md) · [Archive](../../ARCHIVE.md) · [Models](../../MODELS.md)**

[Six tasks](#six-tasks) · [Edits](#edits) · [How the verifier advances](#how-the-verifier-advances) · [Tools](#tools) · [Twelve shorter requests](#twelve-shorter-requests) · [Reproduce](#reproduce) · [Related work](#related-work)

**Archived configuration.** See the [earlier measurements and limits](../../ARCHIVE.md).

Each proposal uses only the current request and its verified continuation. The proposer aligns the last 112 verified tokens against the input, allowing gaps of up to four tokens. A substitution needs at least two observations and a clear winning alignment. The next candidate span includes the same substitutions, even across changing numbers or identifiers. The target model checks every proposal. No prompts, answers, syntax rules or vocabulary are bundled with the proposer. No state persists across requests.

This experiment covers repeated edits in code. The rates below apply to these requests. For general generation see the [20-answer API comparison](../paired-upload/). The data contain timings, counters and digests of synthetic requests and replies. The grades use exact content after trimming and validated tool calls.

[Run the model](../../models/glm54-pair/) · [C++](study.hpp) · [SVG](plot.hpp) · [JSON](edits.json)

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/glm-edits-small-ve83df59edd6e.svg">
  <img alt="Verifying edits on GLM-5.4. Two decode rates and total time for six tasks" src="../../assets/glm-edits-v4f42d8d1f540.svg" width="100%">
</picture>

## Six tasks

A fresh server and a separate warm-up precede each run. **original** uses the initial configuration at a microbatch of 128, the default link and no draft. **dflash** uses paired upload, a 2048-token microbatch, two frames in flight and three draft tokens. Only the proposals change after that. The totals cover six tasks with all follow-ups. The percentage change compares total time to DFlash2 alone. Identical means all request and answer digests matched across every turn, including reasoning, finish reason and tool calls. Errors count empty answers at the limit and invalid calls. Repeats include reasoning, tool and text flags, which can overlap. An audit records the length of every proposal and the number accepted. Audit time includes this logging.

<!-- edit-summary -->
| Variant | All tasks, s | Change | Passed | Identical | Lost / gained | Repeats | Errors |
|:--|--:|--:|--:|--:|--:|--:|--:|
| dflash | 687.77 | — | 6/6 | 6/6 | 0 / 0 | 0 | 0 |
| original | 1646.20 | 139.35% | 6/6 | 4/6 | 0 / 0 | 0 | 0 |
| lookup | 750.73 | 9.15% | 6/6 | 4/6 | 0 / 0 | 0 | 0 |
| remap-audit | 643.88 | -6.38% | 6/6 | 4/6 | 0 / 0 | 0 | 0 |
| growing-audit | 618.81 | -10.03% | 5/6 | 4/6 | 1 / 0 | 0 | 0 |
| sampled-audit | 547.97 | -20.33% | 6/6 | 5/6 | 0 / 0 | 0 | 0 |
| sampled | 543.90 | -20.92% | 6/6 | 4/6 | 0 / 0 | 0 | 0 |
<!-- /edit-summary -->

## Edits

The module test rewrites a C++ header. The segment test changes a Python file within an 18-file bundle. Client throughput equals the number of tokens after the first divided by the time from the first to the last. The measured wall time includes reading the full request. The spans and matches count only the input-based proposer. DFlash2 counters are available separately in the data.

<!-- edit-decode -->
| Variant | Task | Tokens | First token, s | Decode, tok/s | Total, s | Spans | Matched draft tokens | Identical |
|:--|:--|--:|--:|--:|--:|--:|--:|:--|
| dflash | G_module | 1047 | 12.53 | 15.18 | 81.45 | 0 | — | yes |
| original | G_module | 1047 | 35.38 | 7.23 | 180.23 | 0 | — | yes |
| lookup | G_module | 1047 | 12.45 | 13.61 | 89.69 | 250 | 787 / 1000 | yes |
| remap-audit | G_module | 1047 | 12.36 | 26.23 | 52.68 | 11 | 1002 / 1005 | yes |
| growing-audit | G_module | 1047 | 12.83 | 50.62 | 33.91 | 3 | 1014 / 1017 | yes |
| sampled-audit | G_module | 1047 | 12.58 | 57.25 | 31.25 | 2 | 1015 / 1016 | yes |
| sampled | G_module | 1047 | 12.41 | 57.34 | 31.06 | 2 | 1015 / 1016 | yes |
| dflash | G_segment | 415 | 108.38 | 10.79 | 146.74 | 0 | — | yes |
| original | G_segment | 415 | 282.88 | 6.27 | 349.03 | 0 | — | yes |
| lookup | G_segment | 415 | 108.66 | 7.10 | 167.40 | 138 | 260 / 552 | yes |
| remap-audit | G_segment | 415 | 108.63 | 18.36 | 131.18 | 4 | 378 / 384 | yes |
| growing-audit | G_segment | 415 | 108.39 | 22.20 | 127.04 | 3 | 375 / 379 | yes |
| sampled-audit | G_segment | 415 | 108.66 | 26.63 | 124.20 | 2 | 380 / 384 | yes |
| sampled | G_segment | 415 | 109.01 | 26.50 | 124.63 | 2 | 380 / 384 | yes |
| dflash | S_module | 1047 | 12.22 | 15.12 | 81.39 | 0 | — | yes |
| original | S_module | 1047 | 34.80 | 7.22 | 179.76 | 0 | — | yes |
| lookup | S_module | 1047 | 12.17 | 13.64 | 89.19 | 250 | 787 / 1000 | yes |
| remap-audit | S_module | 1047 | 12.15 | 15.22 | 80.88 | 0 | — | yes |
| growing-audit | S_module | 1047 | 12.39 | 15.14 | 81.47 | 0 | — | yes |
| sampled-audit | S_module | 1047 | 12.37 | 58.73 | 30.51 | 2 | 1015 / 1016 | yes |
| sampled | S_module | 1047 | 12.31 | 57.42 | 30.86 | 2 | 1015 / 1016 | yes |
| dflash | L_segment | 415 | 108.65 | 10.85 | 146.82 | 0 | — | yes |
| original | L_segment | 426 | 280.19 | 6.28 | 348.06 | 0 | — | no |
| lookup | L_segment | 426 | 108.24 | 7.09 | 168.63 | 138 | 264 / 552 | no |
| remap-audit | L_segment | 425 | 108.16 | 10.78 | 147.87 | 0 | — | no |
| growing-audit | L_segment | 426 | 107.84 | 10.64 | 148.14 | 0 | — | no |
| sampled-audit | L_segment | 415 | 108.70 | 26.56 | 124.29 | 2 | 380 / 384 | yes |
| sampled | L_segment | 428 | 107.75 | 23.39 | 126.01 | 2 | 379 / 383 | no |
<!-- /edit-decode -->

## How the verifier advances

After matching the prefix, the server evaluates every proposed position in one causal batch. It commits the longest consecutive match and the next token chosen by GLM. Everything after the first disagreement is discarded. The next proposal starts from verified tokens. Only the instrumented variants emit these counters. The job-level statistics include the remaining DFlash2 steps.

<!-- edit-spans -->
| Variant | Task | Accepted / proposed in each span | Total |
|:--|:--|:--|--:|
| remap-audit | G_module | 96/96 · 96/96 · 96/96 · 96/96 · 96/96<br>96/96 · 96/96 · 96/96 · 96/96 · 96/96<br>42/45 | 1002/1005 |
| remap-audit | G_segment | 96/96 · 96/96 · 96/96 · 90/96 | 378/384 |
| growing-audit | G_module | 63/63 · 255/255 · 696/699 | 1014/1017 |
| growing-audit | G_segment | 63/63 · 255/255 · 57/61 | 375/379 |
| sampled-audit | G_module | 63/63 · 952/953 | 1015/1016 |
| sampled-audit | G_segment | 63/63 · 317/321 | 380/384 |
| sampled-audit | S_module | 63/63 · 952/953 | 1015/1016 |
| sampled-audit | L_segment | 63/63 · 317/321 | 380/384 |
<!-- /edit-spans -->

## Tools

The model looks up a value in the input, calls a tool with it and returns the result. Reporting all turns together keeps fast, short replies out of the decode comparison.

<!-- edit-tools -->
| Variant | Task | All turns, s | Passed | Identical |
|:--|:--|--:|:--|:--|
| dflash | G_route | 112.93 | yes | yes |
| original | G_route | 290.78 | yes | yes |
| lookup | G_route | 114.18 | yes | yes |
| remap-audit | G_route | 112.81 | yes | yes |
| growing-audit | G_route | 113.87 | yes | yes |
| sampled-audit | G_route | 113.20 | yes | yes |
| sampled | G_route | 113.79 | yes | yes |
| dflash | O_route | 118.44 | yes | yes |
| original | O_route | 298.34 | yes | no |
| lookup | O_route | 121.64 | yes | no |
| remap-audit | O_route | 118.46 | yes | no |
| growing-audit | O_route | 114.39 | no | no |
| sampled-audit | O_route | 124.51 | yes | no |
| sampled | O_route | 117.54 | yes | no |
<!-- /edit-tools -->

## Twelve shorter requests

These prompts cover code, SQL, structured output, three tool requests and arithmetic. Each build starts once with a fresh process. Times include reading the request and receiving the reply. A dash in the last column means the edit proposer stayed idle. The pass columns use the workload's independent checks. The hashes also cover reasoning and tool calls.

<!-- edit-short -->
Time for 12 tasks **187.17 → 157.17 s**. Passed 12/12 → 12/12. Identical 12/12. Input spans were proposed in 4 of 12 replies. GLM accepted 924/986 tokens.

| Task | DFlash2, s | sampled, s | Before pass | After pass | Identical | Accepted / offered |
|:--|--:|--:|--:|--:|--:|--:|
| edit_py | 23.53 | 14.69 | yes | yes | yes | 251 / 252 |
| ledger | 21.77 | 21.83 | yes | yes | yes | — |
| rename | 21.97 | 19.58 | yes | yes | yes | 163 / 223 |
| tools | 16.54 | 16.58 | yes | yes | yes | — |
| migration | 32.32 | 18.71 | yes | yes | yes | 338 / 339 |
| records | 18.10 | 13.06 | yes | yes | yes | 172 / 172 |
| array | 13.54 | 13.50 | yes | yes | yes | — |
| deliver | 10.54 | 10.56 | yes | yes | yes | — |
| bundle | 19.07 | 19.02 | yes | yes | yes | — |
| schema | 3.36 | 3.35 | yes | yes | yes | — |
| caps | 3.35 | 3.24 | yes | yes | yes | — |
| calc | 3.08 | 3.06 | yes | yes | yes | — |
<!-- /edit-short -->

[Measurements](transfer.json) · [C++ comparison](transfer.hpp). Use the server from the next section with *off*, then *sampled*. Run this once per server. The first request warms the server and is excluded from all 12 results.

~~~bash
native/build/draft-probe 8080 glm54-pair glm 1287 warm edit_py ledger rename tools \
  migration records array deliver bundle schema caps calc
~~~

## Reproduce

Use the [model guide](../../models/glm54-pair/) for weights, building, the link and the two RPC processes. Keep the two-frame transport on both RPCs. Leave the Vulkan tile and expert grouping options off. Use the same coordinator settings for every mode. Temperatures and tool schemas come from the [loopcode suite](../decoding-loops/). The default server loads one slot.

For *original*, use the [API reference settings](../paired-upload/) with the loopcode requests below. Use the unmodified GLM build for *off* (DFlash2 only) and *lookup* (the upstream three-token lookup offering up to four positions first, then DFlash2). The *remap* patch proposes up to 96 positions. The *growing* patch starts at 63, then tries 255 and 767 after completely accepted spans. A gap in a regular edit pattern caps the span. A rejected suffix resets the horizon. The first two patches skip input-based proposals at nonzero temperature. The *sampled* version starts at 63 and tries up to 1023 tokens after a fully accepted span. It handles sampling as well. A proposed span carries no probability distribution. The server calls the target sampler at every position until the first mismatch. Proposals stop before control tokens. The verifier can choose different tokens after a batch shape change, so compare grades and fingerprints as well as times.

Start with a **separate prepared copy** of the normal GLM sources for each patch. Apply one patch per build. Select its matching mode on the coordinator. Appending *-audit* to the mode enables per-span counts. These patches are opt-in. The other models use their standard builds.

~~~bash
# On A, from the project root. Set variant to remap, growing or sampled.
variant=sampled
delta="$PWD/experiments/verified-edits/$variant.patch"
git -C work/llama-glm apply --check --whitespace=error "$delta"
git -C work/llama-glm apply --whitespace=error "$delta"
c++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror -I work/llama-glm/common \
  "experiments/verified-edits/check_$variant.cpp" -o "native/build/check-$variant"
"native/build/check-$variant"
BUILD_DIR="$PWD/build-$variant" tools/build.sh llama-glm

# Both hosts. Configure the link as described in the GLM-5.4 model guide.
pair=(--root "$ROOT" --rail "$RAIL" --nic "$NIC" --local "$LOCAL" --peer "$PEER" --glm54-exchange frames)
# B
native/build/launch glm54-pair rpc1 "${pair[@]}" --run
# A, separate terminal
native/build/launch glm54-pair rpc0 "${pair[@]}" --run

# On A, coordinator. Set mode=off or mode=lookup with build="$PWD/build" for controls.
mode=sampled
build="$PWD/build-sampled"
native/build/launch glm54-pair http "${pair[@]}" --build "$build" --glm54-edit "$mode" \
  --glm54-set loop-iq2 --glm54-mode range --glm54-upload paired --glm54-draft 3 \
  --glm54-kv q8_0 --glm54-ubatch 2048 --glm54-context 32768 --glm54-cache 0 --run

# A, separate terminal. Keep raw runs outside the checkout.
trial=$(mktemp "$ROOT/edits.XXXXXXXX")
native/build/loop-probe --series 8080 glm54-pair glm54 703 loopcode > "$trial"
native/build/loop-probe --report "$trial"
~~~

[Measurements](edits.json) · [Calculation](study.hpp) · [Fixed horizon](remap.patch) · [Growing horizon](growing.patch) · [With sampling](sampled.patch)

## Related work

[Blazedit](https://huggingface.co/blog/ganler/blazedit) combines a draft model and prompt lookup. [EfficientEdit](https://arxiv.org/abs/2506.02780) studies reuse, edit drafting and verification. [Splice Editor](https://arxiv.org/abs/2612.09699) uses the source for unchanged spans and trains an editing model. We test recurring substitutions learned from verified tokens, without fine-tuning. These experiments do not establish priority or comparable speeds across hardware.
