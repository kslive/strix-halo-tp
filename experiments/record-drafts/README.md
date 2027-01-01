# GLM-5.4 · Inferring fields from a partial response

**[Русский](README.ru.md) · [Home](../../README.md) · [Experiments](../../LAB.md) · [Archive](../../ARCHIVE.md) · [Models](../../MODELS.md)**

[Results](#results) · [How it works](#how-it-works) · [Individual requests](#individual-requests) · [Reproducing the runs](#reproducing-the-runs)

**Archived configuration.** See the [earlier measurements and limits](../../ARCHIVE.md).

A new list of numbers goes in. C++ declarations come out. The model generates the first few declarations. A C++ proposer then looks for repeated positions in the output that track changing values in the input. It proposes upcoming declarations and the full model checks each position. The proposer does not contain a C++ grammar, a JSON schema, prompt examples or saved answers.

This is a test of **structured generation**. The first six tasks in the table each transform 68 new records. Use the [main chart](../../README.md) for free generation.

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/glm-fields-small-v9082e2734b69.svg">
  <img alt="End-to-end throughput for six transformations on GLM-5.4 IQ2" src="../../assets/glm-fields-v8c40dd2ab019.svg" width="100%">
</picture>

The bars include prompt processing and the complete streamed reply. Each is the median of two measurements with different inputs. The 40 tok/s marker is a target. Both versions use the same LoopAware IQ2 weights, one request at a time, Q8_0 KV, a 32,768-token window, 2,048-token microbatches and a three-position DFlash2 draft. Both already have [verified edits](../verified-edits/). The only new proposal source in *fields* is the inferred transformation.

## Results

<!-- fields-intro -->
On 12 transformations the median decode rate was **15.51 → 52.49 tok/s**. Including input it was **13.95 → 38.75 tok/s**. The predictor passed 12/12 checks.
<!-- /fields-intro -->

<!-- records-total -->
| Set | Mode | Pass | Output | Decode, tok/s | With input, tok/s | ≥ 40 with input and passed | Time, s |
|:--|:--|--:|--:|--:|--:|--:|--:|
| Transformations | sampled | 12/12 | 12081 | 15.51 | 13.95 | 0/12 | 866.17 |
| Transformations | fields | 12/12 | 12081 | 52.49 | 38.75 | 4/12 | 314.18 |
| Controls | sampled | 6/6 | 1325 | 16.77 | 11.01 | 0/6 | 114.32 |
| Controls | fields | 6/6 | 1325 | 16.81 | 10.42 | 0/6 | 128.07 |
| Open replies | sampled | — | 1280 | 12.41 | 11.30 | — | 113.62 |
| Open replies | fields | — | 1280 | 12.46 | 11.33 | — | 114.01 |
<!-- /records-total -->

Decode speed divides all but the first token by the interval from first to last. The next column divides all output tokens by total request time. Both columns show medians. Time and output are totals including unsuccessful cases. Model loading and one warmup are excluded. The response checks compare trimmed source or parsed JSON. No generated code is run. Control tasks cover filtering and tool calls. The two open prompts have no correctness reference.

## How it works

The proposer first tries the existing edit rule. If that finds no span, it reads at most 4,096 input tokens and 512 verified output tokens. It separates groups of digits and letters from individual separators. It searches for repeated blocks with at least three examples and a field with three distinct values. Changing fields must either track a regular input position exactly or follow a one-to-one mapping observed across at least four blocks. Inconsistent matches, missing fields and unknown values limit speculation.

The proposer tokenizes across the last 24 verified tokens to handle boundaries inside numbers. A disagreement in that prefix discards the proposal. The initial budget is 63 tokens. A fully accepted block can raise it to 1,023. A rejection resets it. There are no precomputed answers or calls to another service. Kernel rounding and batch shapes can still affect the generated text. Check the grades and fingerprints as well as time.

## Individual requests

Each pair shows *sampled → fields*. Exact requires matching output fingerprints, including any reasoning, tool calls, length and finish reason. Only the first set logs the internal breakdown by proposer. The second runs without these extra counters. The two open prompts repeat across sets.

<!-- fields-filter -->
Filtering drops rows and breaks the pattern. In the first run GLM accepted 13/169 tokens from the field predictor. Time including input was 28.31 → 35.10 s.
<!-- /fields-filter -->

<!-- records-cases -->
| Seed | Task | Pass | Exact | Tokens | Decode, tok/s | With input, tok/s | Time, s | Field hits / offers |
|--:|:--|:--|:--|--:|--:|--:|--:|--:|
| 7814 | form_binding | yes → yes | yes | 934 → 934 | 15.68 → 56.03 | 14.32 → 41.41 | 65.24 → 22.55 | 882 / 882 |
| 7814 | form_event | yes → yes | yes | 740 → 740 | 15.64 → 51.51 | 13.77 → 35.43 | 53.73 → 20.89 | 687 / 687 |
| 7814 | form_ledger | yes → yes | yes | 1148 → 1148 | 15.23 → 53.00 | 13.63 → 37.21 | 84.24 → 30.85 | 1067 / 1067 |
| 7814 | form_array | yes → yes | yes | 1294 → 1294 | 15.52 → 51.70 | 14.17 → 39.40 | 91.30 → 32.84 | 1216 / 1216 |
| 7814 | form_table | yes → yes | yes | 1202 → 1202 | 15.45 → 52.96 | 14.14 → 39.98 | 85.01 → 30.06 | 1137 / 1137 |
| 7814 | form_switch | yes → yes | yes | 726 → 726 | 15.50 → 52.33 | 13.49 → 35.16 | 53.81 → 20.65 | 685 / 685 |
| 7814 | flagged | yes → yes | yes | 368 → 368 | 15.99 → 12.34 | 13.00 → 10.48 | 28.31 → 35.10 | 13 / 169 |
| 7814 | tools | yes → yes | yes | 182 → 182 | 16.86 → 16.83 | 11.05 → 11.03 | 16.46 → 16.50 | 0 / 0 |
| 7814 | exclude | yes → yes | yes | 113 → 113 | 17.34 → 17.17 | 9.26 → 9.23 | 12.20 → 12.25 | 0 / 0 |
| 7814 | en_sky | — | yes | 320 → 320 | 11.07 → 11.05 | 10.21 → 10.18 | 31.35 → 31.43 | 0 / 0 |
| 7814 | ts_queue | — | yes | 320 → 320 | 13.95 → 13.73 | 12.57 → 12.35 | 25.46 → 25.92 | 0 / 0 |
| 2197 | form_binding | yes → yes | yes | 928 → 928 | 15.65 → 56.43 | 14.34 → 41.73 | 64.69 → 22.24 | — |
| 2197 | form_event | yes → yes | yes | 737 → 737 | 15.68 → 51.45 | 13.72 → 35.58 | 53.72 → 20.71 | — |
| 2197 | form_ledger | yes → yes | yes | 1152 → 1152 | 15.30 → 54.94 | 13.69 → 38.11 | 84.18 → 30.23 | — |
| 2197 | form_array | yes → yes | yes | 1292 → 1292 | 15.43 → 52.43 | 14.12 → 40.04 | 91.50 → 32.27 | — |
| 2197 | form_table | yes → yes | yes | 1202 → 1202 | 15.42 → 52.55 | 14.14 → 40.21 | 85.04 → 29.90 | — |
| 2197 | form_switch | yes → yes | yes | 726 → 726 | 15.53 → 52.12 | 13.52 → 34.57 | 53.71 → 21.00 | — |
| 2197 | flagged | yes → yes | yes | 367 → 367 | 15.95 → 12.23 | 12.94 → 10.37 | 28.35 → 35.40 | — |
| 2197 | tools | yes → yes | yes | 182 → 182 | 16.67 → 16.79 | 10.97 → 11.01 | 16.60 → 16.52 | — |
| 2197 | exclude | yes → yes | yes | 113 → 113 | 16.93 → 17.17 | 9.11 → 9.20 | 12.40 → 12.29 | — |
| 2197 | en_sky | — | yes | 320 → 320 | 11.67 → 11.68 | 10.69 → 10.70 | 29.95 → 29.91 | — |
| 2197 | ts_queue | — | yes | 320 → 320 | 13.16 → 13.24 | 11.91 → 11.96 | 26.87 → 26.75 | — |
<!-- /records-cases -->

## Reproducing the runs

Use the [model guide](../../models/glm54-pair/) for weights, prepared sources, the link and the two RPC processes in *frames* mode. Begin with a fresh prepared GLM coordinator on A. The second patch applies on top of the first. Build the client, the tests and the coordinator from the project root.

~~~bash
cmake --build native/build --target record-probe check_record_drafts launch
native/build/record-probe --check
native/build/check_record_drafts
for change in verified-edits/sampled.patch record-drafts/fields.patch; do
    delta="$PWD/experiments/$change"
    git -C work/llama-glm apply --check --whitespace=error "$delta" &&
    git -C work/llama-glm apply --whitespace=error "$delta" || exit 1
done
c++ -O2 -std=c++17 -Wall -Wextra -Wpedantic -Werror -I work/llama-glm/common \
  experiments/record-drafts/check_fields.cpp -o native/build/test-fields
native/build/test-fields
BUILD_DIR="$PWD/build-fields" tools/build.sh llama-glm
~~~

Start each run with a fresh server and both RPC processes. On A use the coordinator settings below. In another terminal run the client once per server. The first request warms up the model. Save each run to a separate file outside the repository.

| # | --glm54-edit | seed | order |
|--:|:--|--:|:--|
| 1 | sampled-fields-audit | 7814 | forward |
| 2 | sampled | 7814 | forward |
| 3 | sampled | 2197 | reverse |
| 4 | sampled-fields | 2197 | reverse |

~~~bash
mode=sampled-fields-audit
native/build/launch glm54-pair http --root "$ROOT" --rail "$RAIL" --nic "$NIC" \
  --local "$LOCAL" --peer "$PEER" --glm54-exchange frames --build "$PWD/build-fields" \
  --glm54-edit "$mode" --glm54-set loop-iq2 --glm54-mode range --glm54-upload paired \
  --glm54-draft 3 --glm54-kv q8_0 --glm54-ubatch 2048 --glm54-context 32768 --glm54-cache 0 --run
~~~

~~~bash
forward=(warm form_binding form_event form_ledger form_array form_table form_switch flagged tools exclude en_sky ts_queue)
reverse=(warm ts_queue en_sky exclude tools flagged form_switch form_table form_array form_ledger form_event form_binding)
seed=7814
steps=("${forward[@]}")
native/build/record-probe --plan "$seed" "${steps[@]}"
native/build/record-probe 8080 glm54-pair glm "$seed" "${steps[@]}"
~~~

For the reverse run use `seed=2197` and `steps=("${reverse[@]}")`. Check the server log for `STRIX_WEAVE mode 1` on fields runs and mode 0 on the control. Use `--glm54-edit sampled` to return to the original edit proposer.

[Engine change](fields.patch) · [Client](../../native/cli/record-probe.cpp) · [Measurements](times.json) · [Validation](study.hpp)
