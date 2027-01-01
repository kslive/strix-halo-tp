# Reproducing the read-ahead measurements

**[Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

[Start with a control](#start-with-a-control) · [Build the optional kernels](#build-the-optional-kernels) · [Capture and compare](#capture-and-compare)

[Results](README.md) · [Named profiles](profiles.json) · [Launch code](../../native/src/read_ahead.cpp) · [Report code](../../native/src/ahead_report.cpp)

## Start with a control

Use the [native tools and build instructions](../../docs/BUILD.md) and [two-host setup](../../docs/RUN.md) for the model. The same pinned weights, draft, quantization and context are required on both machines. Build on a separate path. A named profile changes only the listed flags and, where necessary, the experimental binary. Running without the new option gives the original launch plan.

For Flash Next Q4, build `gufo-rx4` on both hosts. The control and the fixed 6 MiB setting use the same build. Start both ranks once per setting, then stop both before starting the next. Set `ROOT` to the data directory and `RAIL` to the local RDMA device as in the two-host setup.

```bash
MODEL=qwen38-flash-next-q4
PROFILE=cover6
# A uses rank0. Use rank1 on B with the same model and profile.
ROLE=rank0
native/build/launch "$MODEL" "$ROLE" --root "$ROOT" --rail "$RAIL" --read-ahead "$PROFILE"
native/build/launch "$MODEL" "$ROLE" --root "$ROOT" --rail "$RAIL" --read-ahead "$PROFILE" --run
```

The first command previews the launch. Repeat with `PROFILE=base`. Only compare settings from the same model section in [profiles.json](profiles.json). A control named `compiled` or `compiled6` uses that experiment's custom executable with the optional feature disabled. The transport can differ between a stock control and a custom executable. Use the same-build control to isolate kernel effects.

## Build the optional kernels

The [patch helper](apply.sh) checks a prepared Git worktree. It checks the diff and adds the required headers without committing. The [CPU tests](check.sh) require a C++20 compiler and no GPU.

| Patch in profiles.json | Source change | Apply to |
| :-- | :-- | :-- |
| `stock` | Configuration only | [Normal build](../../docs/BUILD.md) |
| `dense` | [FP32 add and weight reads](dense/) · [Patch](dense/prime27.patch) · [Shape checks](dense/strix27.hpp) | Fresh Gufo RX4 |
| `sliced` | [27B Q5_K and IQ4_XS grids](sliced/) · [Dispatch](sliced/strix_sliced.hpp) | Fresh Gufo RX4 |
| `gufo` | [Read stride and group count](gufo/) · [Patch](gufo/hint.patch) · [Reader policy](gufo/strix_hint.hpp) | Fresh Gufo RX4 |
| `payload` | [Vary the cap by exchange size](payload/) · [Patch](payload/payload.patch) · [Byte limits](payload/strix_payload.hpp) | Apply after `gufo` |
| `price` | [DFlash width from measured cycle times](price/) · [Selector](price/strix_dflash.hpp) | Apply after `gufo` and `payload` |
| `laguna-q6` | [Dense Q6_K layers](../glm-q6/rows.patch) · [Portable linking](../glm-q6/portable.patch) | Fresh Laguna for the `base` control |
| `laguna` | The same Q6_K and linker changes plus [projection and router limits](laguna/kda.patch) · [Bounds](laguna/strix_kda.hpp) | Fresh Laguna for the read tests |

The example builds the Gufo variant. Replace `gufo` in both calls to `apply.sh` with `dense` or `sliced` for the two independent 27B tests. Start each from a fresh tree. For a `payload` experiment, apply `gufo` and then `payload`. Add `price` as a third patch for the DFlash experiment. Compile after the last step. Keep a separate build directory per variant.

```bash
testdir=experiments/read-ahead
bash "$testdir/check.sh"
export SRC_DIR="$PWD/work/read-gufo" BUILD_DIR="$PWD/build/read-gufo"
native/build/prepare --out "$SRC_DIR" gufo-rx4 muse
bash "$testdir/apply.sh" "$SRC_DIR/gufo-rx4" gufo --check
bash "$testdir/apply.sh" "$SRC_DIR/gufo-rx4" gufo
bash tools/build.sh gufo-rx4
```

For GLM, the transport library comes from the regular Gufo build. Both sides of the comparison run the [dense Q6_K kernels](../glm-q6/) in mode 1. The `--read-ahead` profiles set `STRIX_GLM_Q6_ROWS=1` on both ranks. For the `base` control, use a separate directory and replace the final `laguna` argument of `apply.sh` with `laguna-q6`. Apply each variant to its own fresh tree.

```bash
export SRC_DIR="$PWD/work/read-laguna" BUILD_DIR="$PWD/build/read-laguna"
native/build/prepare --out "$SRC_DIR" gufo muse laguna
bash experiments/read-ahead/apply.sh "$SRC_DIR/laguna" laguna
bash tools/build.sh gufo
bash tools/build.sh laguna
```

Pass `--build "$BUILD_DIR"` on **both** launch commands for an alternate build. The launcher checks required marker strings before execution. Verify the executable digest for each host and check the startup log for the active options. A marker only establishes that support is compiled in. It cannot prove a particular execution path ran.

## Capture and compare

Use `qwen`, `glm` or `muse` as the benchmark family. Run the client on A. The prompt plan is available with `--plan` in place of `--out`. Each output path must be new.

```bash
FAMILY=qwen
OUT=$(mktemp -d)
for suite in speed cross-forward cross-reverse smoke quality; do
    native/build/bench --model "$MODEL" --family "$FAMILY" --port 8080 \
        --suite "$suite" --digests --out "$OUT/$suite.jsonl"
done
```

The `combine` stage repeats each individual setting against the original profile within a combined-settings test. Each side must include a fresh forward pass followed by a fresh reverse pass. The `repeat` rows for the combined candidates use the same control sessions. For Flash Next Q4, the `combine` comparison with `width-fixed` uses two independent ten-request passes. Its separate `verify` speed comparison uses one twenty-request pass after the twelve additional tasks. The request counts are equal, but the prior requests differ.

The short suite uses ten 320-token prompts. For most models `speed` includes the reverse pass after the first ten. The Muse preset runs one order. The initial parameter sweep used one pass and one fresh warm-up per setting. The two orders in a repeated comparison use the same prompts. The `cross-*` suites use [12 further prompts](../deepseek-projections/holdout.json) with a 1,024-token limit. The `long-*` suites use the ten Qwen speed prompts with a 2,048-token limit. Both longer suites allow natural stops. Check the actual length in the data.

- **Median** takes the middle per-request decode rate. **Pooled** divides the sum of generated token intervals by the sum of the decode durations. A 320-token answer contributes 319 intervals from first to last token. The change column uses pooled rates.
- **First token** is the median time from the start of the request to its first output token. Warm-up, model loading and first-token latency are excluded from decode throughput.
- **Matched** requires equal visible-output and tool-call digests, finish reason and output token count. Reasoning text is excluded from the digest. A match is a reproducibility check. Quality is measured with [separate graded tasks](../../bench/fixed24.json).
- **Sensitivity** recomputes the pooled change after excluding each distinct prompt in turn. All occurrences of that prompt are removed together. The minimum and maximum show dependence on a single prompt. They do not estimate a statistical confidence interval.

### Reproduce the Qwen4 comparison

Use the loop above to inspect all suites. To reproduce the separate-prompt test, restart both ranks with the same profile before **each** order and run the corresponding suite first. The client sends a warm-up before the measured rows. The benchmark excludes it. Repeat with the other profile, alternating the order of the profiles as well. Loading and warming the model are outside the timed interval.

| Session after a fresh load | Suite sequence | Use |
| :-- | :-- | :-- |
| 1 | `long-forward` | First half of long comparison |
| 2 | `long-reverse`, `speed`, `cross-forward`, `smoke`, `quality` | Second half, prefix reuse, earlier forward pass and graded checks |
| 3 | `cross-reverse`, `speed` | Reverse pass on other prompts, then repeated short requests |
| 4 | `cross-forward`, `speed` | Fresh forward pass on other prompts, then repeated short requests |

The 24-row `verify` comparison of `holdout` combines sessions 4 and 3. The earlier 24-row `repeat` comparison combines sessions 2 and 3. They share session 3. The three `speed` captures are numbered in session order. A full hit means the server reported the entire input prefix as cached. The tuning chart uses independent `short-forward` and `short-reverse` captures. It does not pool these cached repeats with the original measurements.

### Recompute the checked-in results

[Raw rows](runs.json) contain public task identifiers, prompt lengths, generated token counts, relative timings, stop reasons, response digests, grades and reasoning lengths. Rows omit warm-ups. [Comparisons](summary.json) reference each profile by name. A run can serve as the control for multiple comparisons. The number of responses counts each capture once.

```bash
native/build/ahead --check
native/build/ahead
native/build/ahead --ru
native/build/ahead --json
```

The reporter checks task order, limits, timestamps, profile references and paired prompt lengths before computing metrics. It compares retained digests and grades. It cannot reconstruct missing responses or independently regrade discarded text.

### Updating the model table

The [speed chart](../../README.md#models), [response-time chart](../../RESULTS.md#response-time) and [results table](../../RESULTS.md) use the same API captures. Both use the same per-request median, gain and model order. The second chart on the [home page](../../README.md#what-the-patches-changed) is a separate [engine comparison](../engine-pairs/). The timing chart also reports the median time from the request to token 320, computed from the recorded final timestamps. The [engine study](README.md) uses pooled timings from separate paired experiments. A faster isolated run changes only the study.

For each model measured through the serving API, including a retest of the original `base` profile, record an `api` comparison for each of `speed`, `smoke` and `quality`. Pair a pilot and an API capture of the same suite, order and profile. Speed requires matching output digests, token counts and stop reasons. Checks must agree task by task. The [page generator](../../native/src/pages_current.cpp) keeps the measured single-host rate, computes the new paired median and gain, and ranks the rows again. The [current API retest](../verified-drafts/api/) supplies the serving medians used on the home page. Its DeepSeek snapshot replaces the [earlier deployment series](../../models/deepseek-v41-flash/deployed.json).

After adding measurements, rebuild the [native tools](../../native/README.md) and run these commands from the repository root.

```bash
(
  set -eu
  folder=experiments/read-ahead
  tmp=$(mktemp "$folder/summary.XXXXXXXX")
  trap 'rm -f -- "$tmp"' EXIT
  native/build/ahead --json > "$tmp"
  mv "$tmp" "$folder/summary.json"
  native/build/ahead --check
  native/build/pages --write
  native/build/pages --check
  ctest --test-dir native/build --output-on-failure
)
```

Review both READMEs and the desktop and phone SVGs together. Image names include a content hash. Include the new files and remove an older image only after checking that no page links to it.
