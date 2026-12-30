# Verified drafts for tools and structured edits

[Русский](README.ru.md) · [Overview](../../README.md) · [Muse build](../../models/muse-glimmer-15-30b/)

<!-- draft-summary -->
**Muse Glimmer** completed 10 successful tool requests in **27.38 s** instead of 137.12 s (5.01×). Over the entire suite, the time for 56 responses fell by **42.7%**. Every output matched the original, including 8 failed checks.

| Model | Passed | Total seconds on passing requests | Time saved | Decode tok/s |
| :-- | --: | --: | --: | --: |
| Muse Glimmer 1.5 30B | 48/56 | 304.46 → 194.88 | **36.0%** | 47.7 → 85.8 |
| Qwen3.8 Flash Next Q4 | 47/56 | 146.27 → 135.57 | **7.3%** | 118.2 → 131.5 |

Both builds produced identical responses in **112/112** comparisons, including failed checks. Each row uses that model’s own baseline.
<!-- /draft-summary -->

<picture>
    <source media="(max-width: 600px)" srcset="../../assets/draft-time-small-v6a7f2f041194.svg">
    <img alt="Time for tool calls on Muse and mean time per passing request for each model, before and after the C++ patches." src="../../assets/draft-time-v6ad3d9e5841a.svg">
  </picture>

## What changed

### Muse Glimmer

Muse previously generated one token at a time whenever a grammar constrained the answer. In [this C++ patch](muse.patch), the two ranks can run their existing speculative decoder when both have the same grammar. The main model still verifies each proposed token. The change applies to one active sequence with greedy decoding. Sampling, log probabilities, penalties, explicit reasoning budgets and constraints unavailable on the peer keep the original path.

For ordinary prose and code without a tool schema, this change leaves generation alone. The gains depend on how much of a request uses the constrained path.

### Qwen

The model shows how it wants to write a record. The patch looks for the same transformation in two completed rows, then proposes fields from the next row. For example, it can reuse the order and whitespace of a JSON object when converting a table, or repeat a rename after the verified prefix confirms the edit. The proposal is local to the current step. The verifier still decides which tokens to emit. Ambiguous field matches fall back to the existing decoder.

This fast path requires a single active sequence at zero temperature. It skips log probabilities and explicit reasoning budgets. Tool arguments are ordinary draft tokens. The test client validates them without executing any tools.

## Results

The tables include all requests and failures. The chart includes only passing requests. Text and code must be nonempty and match the original output. The two long-input tasks and short questions with known answers appear separately in the tables.

<picture>
    <source media="(max-width: 600px)" srcset="../../assets/draft-mix-small-vc7c2308305de.svg">
    <img alt="Total seconds spent on passing tasks per model and request family, before and after the patch." src="../../assets/draft-mix-v2954a3b2fdc4.svg">
</picture>

<!-- draft-table -->
### Muse Glimmer 1.5 30B

Paired responses **56/56**  ·  Passed in both builds **48/56**  ·  [Measurements](results/muse.json)

| Requests | Pass | Total seconds | Time saved | Decode tok/s | First event, ms | Faster |
| :-- | --: | --: | --: | --: | --: | --: |
| All responses | 48/56 | 359.17 → 205.74 | 42.7% | 43.1 → 89.2 | 593 → 592 | 38/56 |
| Original first | 24/28 | 179.56 → 102.74 | 42.8% | 43.1 → 89.4 | 598 → 589 | 18/28 |
| Patch first | 24/28 | 179.61 → 103.00 | 42.7% | 43.1 → 89.1 | 588 → 592 | 20/28 |
| Passed only | 48/48 | 304.46 → 194.88 | 36.0% | 47.7 → 85.8 | 613 → 616 | 33/48 |
| Tools, passed | 10/10 | 137.12 → 27.38 | 80.0% | 20.6 → 169.9 | 1522 → 1415 | 10/10 |
| Data and edits, passed | 14/14 | 26.66 → 26.80 | -0.5% | 221.3 → 219.7 | 756 → 745 | 8/14 |
| Open generation, nonempty | 16/16 | 108.88 → 108.94 | -0.1% | 49.9 → 49.9 | 396 → 401 | 10/16 |
| Long inputs | 4/4 | 29.89 → 29.85 | 0.1% | 144.0 → 148.1 | 6779 → 6760 | 2/4 |
| Short checks | 4/10 | 4.80 → 4.72 | 1.7% | 64.0 → 69.6 | 394 → 400 | 6/10 |

Same failures in both builds `calc` (2/2), `spot_04` (2/2), `spot_17` (2/2), `tools` (2/2).

<details>
<summary>Breakdown by prompt, including failures</summary>

| Task | Pass | Total seconds | Time saved | Decode tok/s | First event, ms | Faster |
| :-- | --: | --: | --: | --: | --: | --: |
| `array` | 2/2 | 2.60 → 2.53 | 2.7% | 208.2 → 213.0 | 602 → 583 | 2/2 |
| `batch` | 2/2 | 22.36 → 4.94 | 77.9% | 20.5 → 171.5 | 1562 → 1473 | 2/2 |
| `bundle` | 2/2 | 28.37 → 5.58 | 80.3% | 20.5 → 178.0 | 1584 → 1448 | 2/2 |
| `calc` | 0/2 | 0.95 → 0.95 | -0.2% | 11.6 → 14.5 | 389 → 407 | 0/2 |
| `caps` | 2/2 | 0.96 → 0.95 | 0.8% | 121.4 → 125.5 | 389 → 388 | 2/2 |
| `deliver` | 2/2 | 31.43 → 5.84 | 81.4% | 20.6 → 168.6 | 1385 → 1331 | 2/2 |
| `edit_py` | 2/2 | 3.81 → 3.82 | -0.1% | 221.3 → 226.9 | 772 → 801 | 1/2 |
| `en_city` | 2/2 | 20.07 → 20.08 | -0.1% | 33.2 → 33.2 | 385 → 397 | 1/2 |
| `en_clock` | 2/2 | 18.12 → 18.15 | -0.2% | 36.9 → 36.9 | 398 → 405 | 1/2 |
| `en_sky` | 2/2 | 14.84 → 14.88 | -0.3% | 45.7 → 45.5 | 410 → 401 | 1/2 |
| `exclude` | 2/2 | 43.31 → 7.42 | 82.9% | 20.7 → 173.6 | 1534 → 1437 | 2/2 |
| `flagged` | 2/2 | 4.60 → 4.60 | 0.0% | 224.5 → 220.9 | 778 → 753 | 1/2 |
| `go_pool` | 2/2 | 7.69 → 7.80 | -1.4% | 93.0 → 91.7 | 405 → 409 | 1/2 |
| `ledger` | 2/2 | 3.68 → 3.70 | -0.7% | 228.7 → 228.6 | 604 → 616 | 1/2 |
| `locate` | 2/2 | 12.40 → 12.47 | -0.5% | 21.8 → 19.3 | 6015 → 6025 | 0/2 |
| `long` | 2/2 | 17.49 → 17.39 | 0.6% | 163.1 → 172.1 | 7567 → 7578 | 2/2 |
| `migration` | 2/2 | 5.23 → 5.43 | -3.9% | 220.9 → 209.2 | 937 → 944 | 0/2 |
| `py_cache` | 2/2 | 7.85 → 7.86 | -0.1% | 90.6 → 90.9 | 395 → 406 | 1/2 |
| `records` | 2/2 | 2.93 → 2.92 | 0.5% | 221.0 → 225.2 | 603 → 611 | 2/2 |
| `rename` | 2/2 | 3.81 → 3.81 | 0.1% | 217.4 → 217.7 | 795 → 795 | 1/2 |
| `ru_rail` | 2/2 | 24.71 → 24.70 | 0.0% | 26.8 → 26.7 | 411 → 379 | 1/2 |
| `rust_csv` | 2/2 | 6.34 → 6.25 | 1.4% | 115.1 → 117.2 | 388 → 395 | 2/2 |
| `schema` | 2/2 | 0.96 → 0.96 | 0.2% | 133.4 → 172.4 | 381 → 402 | 1/2 |
| `spot_04` | 0/2 | 0.98 → 0.94 | 3.5% | 14.9 → 11.8 | 420 → 386 | 2/2 |
| `spot_17` | 0/2 | 0.95 → 0.91 | 4.3% | 12.5 → 14.0 | 395 → 383 | 1/2 |
| `tool` | 2/2 | 11.65 → 3.59 | 69.2% | 20.2 → 140.0 | 1403 → 1286 | 2/2 |
| `tools` | 0/2 | 51.83 → 8.05 | 84.5% | 20.6 → 176.4 | 1392 → 1362 | 2/2 |
| `ts_queue` | 2/2 | 9.25 → 9.21 | 0.4% | 75.5 → 76.3 | 384 → 409 | 2/2 |

</details>

### Qwen3.8 Flash Next Q4

Paired responses **56/56**  ·  Passed in both builds **47/56**  ·  [Measurements](results/flash-q4.json)

| Requests | Pass | Total seconds | Time saved | Decode tok/s | First event, ms | Faster |
| :-- | --: | --: | --: | --: | --: | --: |
| All responses | 47/56 | 151.36 → 140.67 | 7.1% | 118.6 → 131.7 | 302 → 294 | 40/56 |
| Original first | 24/28 | 76.67 → 70.56 | 8.0% | 118.3 → 132.8 | 319 → 292 | 26/28 |
| Patch first | 23/28 | 74.70 → 70.12 | 6.1% | 118.9 → 130.5 | 296 → 294 | 14/28 |
| Passed only | 47/47 | 146.27 → 135.57 | 7.3% | 118.2 → 131.5 | 284 → 271 | 36/47 |
| Tools, passed | 7/7 | 10.82 → 9.72 | 10.2% | 158.0 → 183.7 | 587 → 576 | 5/7 |
| Data and edits, passed | 14/14 | 36.28 → 27.93 | 23.0% | 169.6 → 231.5 | 393 → 385 | 12/14 |
| Open generation, nonempty | 16/16 | 62.82 → 62.43 | 0.6% | 85.4 → 85.9 | 179 → 174 | 10/16 |
| Long inputs | 4/4 | 34.79 → 33.95 | 2.4% | 159.2 → 225.8 | 8145 → 8091 | 4/4 |
| Short checks | 6/10 | 2.42 → 2.38 | 1.4% | 93.2 → 93.9 | 174 → 170 | 8/10 |

Same failures in both builds `calc` (2/2), `deliver` (1/2), `exclude` (2/2), `spot_04` (2/2), `tools` (2/2).

<details>
<summary>Breakdown by prompt, including failures</summary>

| Task | Pass | Total seconds | Time saved | Decode tok/s | First event, ms | Faster |
| :-- | --: | --: | --: | --: | --: | --: |
| `array` | 2/2 | 2.60 → 1.89 | 27.3% | 166.4 → 251.5 | 278 → 268 | 2/2 |
| `batch` | 2/2 | 3.41 → 2.74 | 19.5% | 159.7 → 219.1 | 606 → 599 | 2/2 |
| `bundle` | 2/2 | 4.22 → 4.20 | 0.5% | 164.9 → 165.9 | 647 → 647 | 1/2 |
| `calc` | 0/2 | 0.41 → 0.41 | 0.6% | 75.8 → 76.0 | 176 → 175 | 1/2 |
| `caps` | 2/2 | 0.55 → 0.53 | 3.0% | 106.4 → 107.5 | 170 → 163 | 2/2 |
| `deliver` | 1/2 | 2.49 → 2.11 | 15.2% | 148.5 → 191.8 | 547 → 539 | 1/2 |
| `edit_py` | 2/2 | 5.30 → 3.15 | 40.6% | 158.4 → 308.3 | 457 → 448 | 2/2 |
| `en_city` | 2/2 | 10.10 → 10.01 | 0.9% | 65.7 → 66.3 | 181 → 177 | 1/2 |
| `en_clock` | 2/2 | 9.46 → 9.42 | 0.4% | 70.5 → 70.7 | 183 → 181 | 1/2 |
| `en_sky` | 2/2 | 8.05 → 8.01 | 0.5% | 83.2 → 83.6 | 177 → 174 | 1/2 |
| `exclude` | 0/2 | 1.61 → 1.62 | -0.6% | 143.2 → 141.9 | 586 → 590 | 0/2 |
| `flagged` | 2/2 | 7.83 → 8.34 | -6.5% | 171.2 → 159.5 | 412 → 410 | 0/2 |
| `go_pool` | 2/2 | 6.44 → 6.42 | 0.5% | 105.0 → 105.4 | 173 → 170 | 1/2 |
| `ledger` | 2/2 | 6.65 → 4.24 | 36.2% | 170.5 → 282.5 | 337 → 318 | 2/2 |
| `locate` | 2/2 | 14.94 → 14.86 | 0.5% | 103.3 → 103.0 | 7399 → 7362 | 2/2 |
| `long` | 2/2 | 19.85 → 19.09 | 3.8% | 162.9 → 237.4 | 8882 → 8828 | 2/2 |
| `migration` | 2/2 | 7.37 → 4.02 | 45.4% | 147.0 → 311.1 | 525 → 517 | 2/2 |
| `py_cache` | 2/2 | 6.40 → 6.33 | 1.0% | 105.9 → 106.7 | 173 → 166 | 2/2 |
| `records` | 2/2 | 2.48 → 2.27 | 8.6% | 273.0 → 306.9 | 358 → 349 | 2/2 |
| `rename` | 2/2 | 4.05 → 4.02 | 0.6% | 170.0 → 170.4 | 393 → 385 | 2/2 |
| `ru_rail` | 2/2 | 10.82 → 10.78 | 0.3% | 61.3 → 61.4 | 182 → 179 | 1/2 |
| `rust_csv` | 2/2 | 5.50 → 5.45 | 0.8% | 124.5 → 125.4 | 178 → 175 | 1/2 |
| `schema` | 2/2 | 0.59 → 0.59 | 1.1% | 114.2 → 115.6 | 172 → 170 | 2/2 |
| `spot_04` | 0/2 | 0.45 → 0.44 | 1.7% | 56.4 → 57.1 | 169 → 166 | 2/2 |
| `spot_17` | 2/2 | 0.42 → 0.42 | 0.4% | 37.0 → 35.8 | 184 → 182 | 1/2 |
| `tool` | 2/2 | 1.45 → 1.42 | 2.1% | 138.2 → 137.6 | 502 → 486 | 1/2 |
| `tools` | 0/2 | 1.88 → 1.88 | 0.1% | 146.8 → 146.1 | 584 → 580 | 1/2 |
| `ts_queue` | 2/2 | 6.05 → 6.00 | 0.8% | 112.0 → 112.9 | 168 → 164 | 2/2 |

</details>
<!-- /draft-table -->

Time includes the prompt, generation and loopback HTTP completion. Each row totals the same requests on both builds. A negative saving means a slowdown. The chart uses mean time per passing request. The table shows both orders including failures and breaks out requests passing in both builds. The first event is the median wait for the first streamed delta. A tool call can arrive as one buffered event.

Decode speed is total server-generated tokens divided by total server decode seconds. The API medians in the [main comparison](../../RESULTS.md) use different prompts and compare one host with two.

## Checks and limits

For Flash Q4 we reused the first set while tuning. An earlier prototype made overly long predictions for tables and took more time than the original. The second set changes the data and reverses the order. The results here describe the selected patch on synthetic tasks. Speedups can vary on other workloads.

- Each order uses a fresh process on both hosts for each build. Both start with one excluded warmup. We ran [28 tasks](study.txt) with the original first, then [the reverse order](mirror.txt) with a different data seed and the patch first. The fixed prose and code prompts repeat. Neither build reported a prompt cache hit.
- [The C++ client](../../native/cli/draft-probe.cpp) uses the [same test definitions](requests.hpp) for both builds. It verifies tool names, argument values and order. The suite also covers structured output, edits, retrieval, ordinary code and prose, and short graded questions. Open generation checks for a nonempty answer without tool calls. The comparison also verifies exact equality to the original. It does not evaluate the correctness of free-form code.
- [The verifier](../../native/src/drafts.cpp) rebuilds the request hash from the data seed and service alias. It requires identical text and tool digests, reasoning digests and lengths, finish reasons, token counts, call counts and grades. Two matching failures still count as failures. Results include all timeouts at the token limit. Two runs per task cannot establish a universal speed or quality guarantee.
- The [published data](results/) contains timing and equality evidence for synthetic requests. The local service name is part of the request hash. A different alias produces a different input hash.

## Reproduce the test

<!-- qwen-build -->
### Qwen

Start with the paired profile linked below. Prepare a second source tree, repeat its read-ahead steps and apply the indicated patch immediately before the build. Use the same binaries on both hosts. Keep the two build directories separate.

| Profile | Patch | First set | Reverse set |
| :-- | :-- | --: | --: |
| [Qwen3.8 Flash Next Q4](../../models/qwen38-flash-next-q4/) | [flash-q4.patch](flash-q4.patch) | 743 | 2197 |

Set `PATCH` to the file in the table. These commands start from the repository root with `SRC_DIR` exported by the selected profile.

~~~bash
set -eu
suite="$PWD/experiments/verified-drafts"
g="$SRC_DIR/gufo-rx4"
git -C "$g" apply --whitespace=error --check "$suite/$PATCH"
git -C "$g" apply --whitespace=error "$suite/$PATCH"
for test in sequences fields maps; do
    c++ -std=c++20 -Wall -Wextra -Werror -O2 -I"$g/src/families/qwen/qwen4exp_engine" \
        "$suite/check_$test.cpp" -o "$SRC_DIR/check_$test"
    "$SRC_DIR/check_$test"
done
bash tools/build.sh gufo-rx4
~~~

Launch with the same profile on both hosts. In the client example below, substitute the served model name, `qwen` for the family and the two set numbers in this table.
<!-- /qwen-build -->

### Muse Glimmer


Build the [native tools](../../docs/BUILD.md) and follow [the Muse profile](../../models/muse-glimmer-15-30b/#matched-engine-tests) for the control. Use distinct working directories. For the trial apply the patch after preparing the same sources. Set the transport, weights, `ROLE` (`rank0` or `rank1`), `ROOT` and `RAIL` following [the launch guide](../../docs/RUN.md). Start both ranks in the documented order.

~~~bash
# From the repository root, on each host
export SRC_DIR="$PWD/work/verified-muse"
export BUILD_DIR="$PWD/build/verified-muse"
native/build/prepare --out "$SRC_DIR" gufo-rx4 muse
bash experiments/read-ahead/apply.sh "$SRC_DIR/gufo-rx4" gufo
patch="$PWD/experiments/verified-drafts/muse.patch"
git -C "$SRC_DIR/muse" apply --check "$patch"
git -C "$SRC_DIR/muse" apply "$patch"
c++ -std=c++20 -Wall -Wextra -Werror -I"$SRC_DIR/muse" \
    experiments/verified-drafts/check_muse.cpp -o "$SRC_DIR/check_muse"
"$SRC_DIR/check_muse"
bash tools/build.sh gufo-rx4
native/build/launch muse-glimmer-15-30b "$ROLE" --root "$ROOT" --rail "$RAIL" \
    --build "$BUILD_DIR" --read-ahead stride-draft --run
~~~

Run the loopback client on the coordinator once per fresh launch. Save each run in a separate directory. Change the model alias and port to the values served there.

~~~bash
suite=experiments/verified-drafts
native/build/draft-probe 8080 muse-glimmer-15-30b muse 743 $(cat "$suite/study.txt") > forward.jsonl
# Use a fresh process for the other build and each order
native/build/draft-probe 8080 muse-glimmer-15-30b muse 915 $(cat "$suite/mirror.txt") > reverse.jsonl
~~~

For an offline check, run `ctest --test-dir native/build --output-on-failure`, then `native/build/pages --check`. The latter regenerates the comparisons and SVG charts in memory and rejects a stale number or image.
