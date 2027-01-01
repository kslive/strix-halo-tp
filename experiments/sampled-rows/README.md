# Qwen · verified drafts while sampling

**[Русский](README.ru.md) · [Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

[What the verifier checks](#what-the-verifier-checks) · [Timing at matched random starts](#timing-at-matched-random-starts) · [JSON key edits](#json-key-edits) · [Run it locally](#run-it-locally)

[C++](modes.hpp) · [SVG](chart.hpp) · [CLI](../../native/cli/compare-runs.cpp)

When the model edits a record, much of the next record can already be present in the prompt. A draft can suggest several tokens of that structure at once. The target model verifies each one. An incorrect suggestion ends the accepted prefix.

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/sampling-time-small-vd5577e3e8ce7.svg">
  <img alt="Qwen on two GPUs. Time and decode speed across sampling modes." src="../../assets/sampling-time-v29698650d579.svg" width="100%">
</picture>

- **Qwen4 35B A3B** · [C++](qwen.patch) · [Fixed starts](sampling/a3b.json) · [Live sampler](live/a3b.json) · [T=0](results/a3b.json) · [JSON edits 1](edits/a3b-0.json) · [JSON edits 2](edits/a3b-1.json) · [Paired edits](paired/a3b.json)

## What the verifier checks

The patch lets an unseeded DFlash2 request use a structural proposal on the wide GPU verification path. It requires one request, support for the current penalty history and no explicit reasoning budget or requested log probabilities. A client-supplied seed keeps the previous path. No entries are added to the prompt, vocabulary or tool schema.

A proposed token d has draft probability one. The verifier accepts it with the target probability p(d). On rejection it samples the remaining tokens with probabilities p(t)/(1 − p(d)). When p(d) equals one, rejection is impossible. The sampler uses the accepted history up to each position, including the presence penalty. If the reduced candidate set cannot decide, the existing full distribution is available.

The same sampling law can lead to different text when random draws differ. These checks cover specific inputs and versions. They do not prove that the error rate is unchanged on arbitrary prompts.

## Timing at matched random starts

A is the previous engine and B adds the patch. We run A then B on one set and B then A on the next. Each pair gets the same initial random state in separate test builds. Both orders enable diagnostic counters. Loading and the first warm-up are excluded. The chart and first table include failures. Decode divides total output tokens by total generation time. Elapsed time includes prompt processing. The final five D rows cover overlapping subsets.

D uses the client settings with thinking off. L and H ask for low and high reasoning. These modes keep the client template flags and use a 2,048-token limit. T keeps the original task template. R also sets a request seed. None sets a temperature. The two open D tasks generate prose and TypeScript. The other fourteen involve constrained edits, structured records and tool calls.

Qwen4 uses an 8 GiB prompt cache. The reader checks the actual hit count for each request and requires both builds in a pair to reuse the same number of input tokens.

- **Qwen4 35B A3B** · Matched starts reused 2,290 input tokens across 8/52 requests. Independent starts reused 2,290 across 8/52.

<!-- sampling-modes -->
| Model | Input | Matched | Passed | A → B, s | Change | Engine, tok/s |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen4 35B A3B | All | 52/52 | 49 | 79.80 → 71.84 | -9.98% | 243.77 → 275.11 |
| Qwen4 35B A3B | D | 32/32 | 29 | 62.39 → 57.63 | -7.62% | 231.15 → 252.46 |
| Qwen4 35B A3B | L | 6/6 | 6 | 5.78 → 4.71 | -18.39% | 283.79 → 373.03 |
| Qwen4 35B A3B | H | 6/6 | 6 | 5.84 → 4.73 | -19.00% | 288.20 → 382.65 |
| Qwen4 35B A3B | T | 4/4 | 4 | 4.00 → 2.97 | -25.72% | 316.32 → 455.69 |
| Qwen4 35B A3B | R | 4/4 | 4 | 1.80 → 1.79 | -0.42% | 302.51 → 303.93 |
| Qwen4 35B A3B | D · AB | 16/16 | 15 | 31.83 → 29.39 | -7.68% | 231.31 → 253.21 |
| Qwen4 35B A3B | D · BA | 16/16 | 14 | 30.55 → 28.25 | -7.55% | 230.99 → 251.69 |
| Qwen4 35B A3B | D · structured | 28/28 | 25 | 26.54 → 21.84 | -17.71% | 327.18 → 422.44 |
| Qwen4 35B A3B | D · open | 4/4 | 4 | 35.85 → 35.79 | -0.15% | 174.55 → 174.75 |
| Qwen4 35B A3B | D · passed only | 29/29 | 29 | 58.42 → 54.36 | -6.94% | 225.48 → 244.07 |

### Timing uncertainty and output limits

The 95% intervals cover changes in elapsed time and engine speed across the 52 matched pairs. We resample task groups on this machine pair. For the four open responses, the test only checks for nonempty text without a tool call. It does not evaluate the prose or execute TypeScript. Reaching the output cap can leave an incomplete answer. The other 48 checks are reported separately.

| Model | Elapsed time, 95% | Decode speed, 95% | Other checks passed | Open responses at limit |
| :-- | --: | --: | --: | --: |
| Qwen4 35B A3B | -20.28% … -3.47% | +3.94% … +34.50% | 45/48 | 2/4 |

### Stock random initialization

| Model | Mode | Requests | Identical | Passed A → B | Lost | Gained | Output tokens A → B | Greedy, identical | Greedy, passed |
| :-- | :-- | --: | --: | --: | --: | --: | --: | --: | --: |
| Qwen4 35B A3B | All | 52 | 37 | 50 → 49 | 1 | 0 | 16860 → 16746 | 56 | 46 |
| Qwen4 35B A3B | D | 32 | 27 | 30 → 29 | 1 | 0 | 12952 → 12834 | — | — |
| Qwen4 35B A3B | L | 6 | 1 | 6 → 6 | 0 | 0 | 1147 → 1165 | — | — |
| Qwen4 35B A3B | H | 6 | 1 | 6 → 6 | 0 | 0 | 1259 → 1245 | — | — |
| Qwen4 35B A3B | T | 4 | 4 | 4 → 4 | 0 | 0 | 1078 → 1078 | — | — |
| Qwen4 35B A3B | R | 4 | 4 | 4 → 4 | 0 | 0 | 424 → 424 | — | — |
<!-- /sampling-modes -->

### API retest

After deployment we repeated the [API test](../verified-drafts/api/) at temperature zero for the main chart. This mode bypasses the new sampling path. We ran the prior build first, then the installed build. All 72 outputs per model matched, including failures. Speed and time cover 20 streams of 320 tokens after warm-up. These timing differences cannot measure a sampling effect.

| Model | Median tok/s | First token, ms | Total, s | Smoke | Graded | Prior file |
|:--|--:|--:|--:|--:|--:|:--|
| [Qwen4 35B A3B](../fast-start/previous/qwen4-35b-a3b.json) | 124.993 → 122.083 | 68.486 → 68.943 | 51.873 → 50.784 | 3/4 | 27/48 | [JSON](previous/qwen4-35b-a3b.json) |

In the second comparison we remove the diagnostic random-state changes and logging. Paired inputs can produce different lengths. We compare grades and output counts separately. Lost means A passed and B failed, gained means the reverse. The greedy checks at temperature zero are a separate set of requests.

## JSON key edits

Each follow-up has 32 fresh inputs for D_patch and 32 for D_rename, which includes longer values. We also repeat the two original D_patch requests four times each. These eight repeats are counted in all. AB and BA split those same 72 pairs by launch order. This targeted follow-up should be read separately from the original sample.

<!-- sampling-edits -->
| Model | Round | Group | Pairs | Identical | Passed A → B | Lost | Gained |
| :-- | --: | :-- | --: | --: | --: | --: | --: |
| Qwen4 35B A3B | 1 | all | 72 | 60 | 50 → 50 | 6 | 6 |
| Qwen4 35B A3B | 1 | D_patch | 32 | 27 | 22 → 19 | 4 | 1 |
| Qwen4 35B A3B | 1 | D_rename | 32 | 25 | 20 → 23 | 2 | 5 |
| Qwen4 35B A3B | 1 | repeat | 8 | 8 | 8 → 8 | 0 | 0 |
| Qwen4 35B A3B | 1 | AB | 36 | 29 | 24 → 23 | 4 | 3 |
| Qwen4 35B A3B | 1 | BA | 36 | 31 | 26 → 27 | 2 | 3 |
| Qwen4 35B A3B | 2 | all | 72 | 66 | 55 → 57 | 2 | 4 |
| Qwen4 35B A3B | 2 | D_patch | 32 | 30 | 22 → 22 | 1 | 1 |
| Qwen4 35B A3B | 2 | D_rename | 32 | 28 | 25 → 27 | 1 | 3 |
| Qwen4 35B A3B | 2 | repeat | 8 | 8 | 8 → 8 | 0 | 0 |
| Qwen4 35B A3B | 2 | AB | 36 | 32 | 25 → 27 | 1 | 3 |
| Qwen4 35B A3B | 2 | BA | 36 | 34 | 30 → 30 | 1 | 1 |
<!-- /sampling-edits -->

### How repeated inputs affect the result

Across the 52 original pairs and both edit rounds, we count 196 calls per build. Each order accounts for 98 calls. For the per-input score, [the C++ reader](distinct.hpp) averages the grades for each identical request body and then gives all 174 distinct requests equal weight. The 95% interval uses 20,000 bootstrap samples of the request groups. It describes these inputs on one machine pair. Many entries are JSON edits.

<!-- sampling-pooled -->
| Model | Pairs | Identical | Passed A → B | AB | BA | Per input, % | Change, pp | 95% interval, pp |
| :-- | --: | --: | --: | --: | --: | --: | --: | --: |
| Qwen4 35B A3B | 196 | 163 | 155 → 156 | 74 → 75 | 81 → 81 | 76.437 → 77.011 | 0.575 | -4.598 … 5.747 |

### Response format

For 148 JSON edits from these 196 pairs we check SHA-256 against the expected object and its Markdown code block variants. The request asks for JSON alone. Fenced responses still fail. The final column includes every other digest, including possible whitespace differences.

| Model | Task | Pairs | Raw JSON A → B | Fenced A → B | Other A → B |
| :-- | :-- | --: | --: | --: | --: |
| Qwen4 35B A3B | D_patch | 82 | 62 → 59 | 20 → 23 | 0 → 0 |
| Qwen4 35B A3B | D_rename | 66 | 47 → 51 | 19 → 15 | 0 → 0 |
<!-- /sampling-pooled -->

### A different start on every edit

We repeated the first 72 edits in two test builds. This time each call has a distinct initial random state, shared only within its pair. The [test patches](test-7141.patch) for AB and [BA](test-13009.patch) use separate reproducible streams. The [reader](paired.hpp) recreates the sequence of 37 initializations per launch, including warm-up. It checks both digests, the inputs, the cache and every response. Warm-ups are excluded. This comparison checks timing for identical output and stays outside the 196 independent pairs.

<!-- sampling-paired -->
| Model | Pairs | Identical | Passed | A → B, s | Change | Engine, tok/s |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen4 35B A3B | All | 72/72 | 52 | 72.40 → 58.32 | -19.44% | 313.32 → 418.03 |
| Qwen4 35B A3B | AB | 36/36 | 24 | 36.72 → 30.02 | -18.25% | 307.51 → 401.74 |
| Qwen4 35B A3B | BA | 36/36 | 28 | 35.68 → 28.30 | -20.66% | 319.37 → 435.74 |
<!-- /sampling-paired -->

To reproduce a round, start a clean process for each build and order. Warm up once with T_warm and set 701. Iterate [edit_plan](followup.hpp) with round 0 for the first 72 pairs or 1 for the second. Use its first 36 entries in AB order and the rest in BA order. Each entry supplies the set number and task to paired-probe. D_patch changes the key prefix. D_rename also has longer field values. Set numbers vary the input text and do not seed generation.

For the matched edit check, apply the corresponding test patch to both clean sources before building the two sides. After each launch, collect the last two fields of each rng-start line in order, as decimal integers separated by one space and terminated with LF. Hash the resulting 37 lines with SHA-256. Deployments never include these test patches.

The [C++ reader](followup.hpp) reconstructs the task, request hash and mode for each entry. You can check the counts and compare a known answer against the recorded digest without the models. A digest alone does not let you reconstruct or grade an unknown response.

## Run it locally

From the repository root, [build the native tools](../../docs/BUILD.md) and replay the recorded comparisons.

~~~bash
D=experiments/sampled-rows
native/build/compare-runs --archive "$D/sampling/a3b.json" --svg sampling.svg
native/build/compare-runs --archive "$D/results/a3b.json"
native/build/check_sampled_rows
native/build/check_sample_cache
native/build/pages --check
~~~

For a new measurement, prepare the two directories separately. Add only this patch to B. Keep the weights, draft, limits, hardware and all other changes identical.

~~~bash
profile=qwen4-gufo-pair
native/build/prepare --profile "$profile" --before sampled-rows --out work/A
native/build/prepare --profile "$profile" --through sampled-rows --out work/B
for side in A B; do
    SRC_DIR="$PWD/work/$side" BUILD_DIR="$PWD/build/$side" bash tools/build.sh gufo-rx4
done
bash experiments/sampled-rows/check-core.sh work/B/gufo-rx4 build/B/gufo-rx4
~~~

The optional [probability test](sample_mass.cpp) calls the engine verifier on point proposals, including rejected tokens. The [history test](sample_history.cpp) compares compact and full distributions across draft boundaries, and exercises the fallback. Run them with a Linux C++20 compiler and ICU development libraries after building the engine.

Use [paired-probe](../../native/cli/paired-probe.cpp) on an isolated endpoint. For each launch, capture the entire list, including its initial warm-up. Run the first group in AB order and the second in BA order. For matched starts, use the same test-only [1097](../block-schedule/test-1097.patch) patch on both copies of the first group and [4169](../block-schedule/test-4169.patch) on both copies of the second, before the build. Enable STRIX_REPEAT_STATS=1 for the paired tests. Keep both initialization patches out of deployed builds. Use the unmodified random initialization for the independent series.

~~~bash
profile=qwen4-gufo-pair
S=experiments/block-schedule
port=8080
# First input set. Repeat on the second build after restarting.
native/build/paired-probe "$port" "$profile" qwen 2933 $(cat "$S/sdk.txt") > a1.jsonl
# Second input set, starting with B.
native/build/paired-probe "$port" "$profile" qwen 4729 $(cat "$S/sdkback.txt") > b2.jsonl
# After all four runs
native/build/compare-runs "$profile" 2933 4729 a1.jsonl b1.jsonl b2.jsonl a2.jsonl --sampling
~~~

The last command returns status 3 if any responses or cache counts differ. Its JSON still shows the grade changes. Time comparisons with a confidence interval require matching results.
