# Reading each GPU’s share of the weights

**[Русский](README.ru.md) · [Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

[Drafts](../verified-drafts/) · [C++ patch](expert-rows.patch)

<picture>
    <source media="(max-width: 600px)" srcset="../../assets/load-time-small-v8dffb6fc1c3f.svg">
    <img alt="Mean time to load the model and bytes read by the two engine processes, before and after splitting reads." src="../../assets/load-time-v3b26a8dbc6d2.svg">
</picture>

This experiment measures the time to load a model after a process restart. The result applies to switches and cold starts. It gives no estimate of steady-state generation speed.

<!-- start-table -->
| Model | Order | Seed | Load seconds | GiB read | Matched | Passed |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen3.8 Flash Next Q4 | AB | 3699 | 49.72 → 28.82 | 152.32 → 110.29 | 35/35 | 31/35 |
| Qwen3.8 Flash Next Q4 | BA | 4338 | 49.13 → 40.32 | 152.32 → 110.29 | 28/28 | 23/28 |
| Qwen3.8 Flash Next Q4 | AB | 4379 | 38.71 → 43.84 | 152.32 → 110.29 | 2/2 | 2/2 |
| Qwen3.8 Flash Next Q4 | BA | 5109 | 38.93 → 29.21 | 152.32 → 110.29 | 2/2 | 2/2 |
| Qwen4 35B A3B | AB | 3699 | 12.08 → 9.57 | 44.23 → 32.13 | 28/28 | 22/28 |
| Qwen4 35B A3B | BA | 4338 | 11.98 → 9.78 | 44.23 → 32.13 | 28/28 | 22/28 |
| Qwen4 35B A3B | AB | 4379 | 12.55 → 9.69 | 44.23 → 32.13 | 2/2 | 2/2 |
| Qwen4 35B A3B | BA | 5109 | 12.41 → 9.90 | 44.23 → 32.13 | 2/2 | 2/2 |
| Qwen4 35B Uncensored | AB | 3699 | 12.09 → 9.68 | 44.23 → 32.13 | 28/28 | 22/28 |
| Qwen4 35B Uncensored | BA | 4338 | 12.67 → 9.39 | 44.23 → 32.13 | 28/28 | 22/28 |
| Qwen4 35B Uncensored | AB | 4379 | 12.32 → 9.97 | 44.23 → 32.13 | 2/2 | 2/2 |
| Qwen4 35B Uncensored | BA | 5109 | 12.60 → 9.67 | 44.23 → 32.13 | 2/2 | 2/2 |

Buffer comparison before GPU upload

- **Qwen3.8 Flash Next Q4** · 98304 ranges, 45508198400 bytes, mean load time 44.12 → 35.55 s (19.4% saved). B was faster in 3/4 pairs.
- **Qwen4 35B A3B** · 40960 ranges, 13153337344 bytes, mean load time 12.26 → 9.73 s (20.6% saved). B was faster in 4/4 pairs.
- **Qwen4 35B Uncensored** · 40960 ranges, 13153337344 bytes, mean load time 12.42 → 9.68 s (22.1% saved). B was faster in 4/4 pairs.

### Time to a ready API

The chart measures weight loading on the slower host. [These timings](readiness.json) start before the preflight checks and end when the coordinator confirms the model on the API. They include both process launches, polling and the final check. We poll about once per second and record elapsed time to 0.1 s. Small differences can be polling noise. The first generation request comes later.

| Model | Order | Seed | A, s | B, s | B − A, s |
| :-- | :-- | --: | --: | --: | --: |
| Qwen3.8 Flash Next Q4 | AB | 3699 | 52.3 | 31.3 | -21.0 |
| Qwen3.8 Flash Next Q4 | BA | 4338 | 53.3 | 42.2 | -11.1 |
| Qwen3.8 Flash Next Q4 | AB | 4379 | 41.4 | 46.5 | 5.1 |
| Qwen3.8 Flash Next Q4 | BA | 5109 | 41.3 | 31.6 | -9.7 |
| Qwen4 35B A3B | AB | 3699 | 13.8 | 11.7 | -2.1 |
| Qwen4 35B A3B | BA | 4338 | 14.1 | 11.8 | -2.3 |
| Qwen4 35B A3B | AB | 4379 | 14.8 | 11.8 | -3.0 |
| Qwen4 35B A3B | BA | 5109 | 14.9 | 11.7 | -3.2 |
| Qwen4 35B Uncensored | AB | 3699 | 14.2 | 11.7 | -2.5 |
| Qwen4 35B Uncensored | BA | 4338 | 15.0 | 11.8 | -3.2 |
| Qwen4 35B Uncensored | AB | 4379 | 13.8 | 13.2 | -0.6 |
| Qwen4 35B Uncensored | BA | 5109 | 14.8 | 11.8 | -3.0 |
<!-- /start-table -->

**Qwen4 35B A3B** · [Two pairs of 28 requests](results/a3b.json) and [two more pairs of 2 requests](retests/a3b.json).

**Qwen4 35B Uncensored** · [Two pairs of 28 requests](results/uncensored.json) and [two more pairs of 2 requests](retests/uncensored.json).

### Flash Q4 · repeated cold starts

Flash Q4 includes the [two original pairs](results/flash-q4.json) and [two more pairs](retests/flash-q4.json) with the same binaries. B saved 30.1% on average in the first two pairs and 5.9% in the next two. For seed 4379, B took 43.84 s against 38.71 s on A despite reading fewer bytes. In the reverse order, B took 29.21 s against 38.93 s. All four pairs count equally. Four observations per build cannot predict how long the next switch will take.

Loading ends before the API receives a request. Each repeat checks two requests after warm-up. To repeat the short check, restart for each build and use the command below in place of the longer suite. For the original comparisons use the full procedure below.

~~~bash
native/build/draft-probe "$PORT" "$MODEL" qwen "$SEED" warm tool array
~~~

A uses the full-block reader. B reads the local slice directly. Both binaries include the same [verified draft code](../verified-drafts/). AB starts the control first, BA starts the modified build first. The timer for each pair of hosts is the larger of the two engine `load_completed.elapsed_ms` values. Reads are the sum of both Linux processes’ `/proc/PID/io` counters (`read_bytes`) at readiness, before any client prompt. Filesystem and hardware caches stay intact. The plots use arithmetic means of all listed starts. The passing column counts strict successes shared by both binaries, after one warm-up per launch.

## Read path and checks

This ports the [DeepSeek reader](../deepseek-load/) to Qwen’s expert projections. The two stations still have full local weight files. A read qualifies if there is exactly one range, a single local destination, at least 128 KiB per requested span, and at most half the row is needed. The reader aligns reads to 4 KiB, packs bytes into the normal staging buffer and synchronizes the original upload stream. Narrow spans, multi-range copies and any failed direct reads go through the full-block path. No quantization or tensor math changes.

A separate audit build reads both ways, compares every selected byte with `memcmp` before the GPU copy and aborts on the first mismatch. Its duplicate reads and timings are excluded. The response checks compare text and reasoning hashes, generated tokens, tool counts, stop reasons and grades. Exact equality here is limited to the tested inputs. Inspect the [raw comparisons](results/) or regenerate the tables and charts with `native/build/pages --check`.

## Reproduce from the repository root

Choose a measured Qwen profile from the table. [Profile preparation](../verified-drafts/#prepare-the-accelerated-engines) includes the row reader on these profiles. A uses the earlier reader. B adds only this patch. Use fresh directories on both hosts. To disable the new reads at runtime set `STRIX_READ_SLICE=0` for the engine. For the independent audit add `-DSTRIX_AUDIT_SLICES=1` when compiling `weight_upload.cpp` in a third build based on B. `STRIX_SLICED` reports the number of ranges, source bytes, aligned request bytes and fallbacks. `STRIX_AUDITED` counts the checked bytes.

~~~bash
set -eu
bash experiments/deepseek-load/check.sh --sanitizers
profile=qwen-quality-pair
for v in A B; do
  export SRC_DIR="$PWD/work/rows-$profile-$v"
  export BUILD_DIR="$PWD/build/rows-$profile-$v"
  stage=--before
  if [ "$v" = B ]; then stage=--through; fi
  native/build/prepare --profile "$profile" "$stage" fast-start --out "$SRC_DIR"
  bash tools/build.sh gufo-rx4
done
~~~

On the first host, set `PORT` to the server port, `MODEL` to the served alias, and `SEED` to the seed in the table. For AB use [broad.txt](broad.txt) on Flash Q2 and Q4 or [study.txt](../verified-drafts/study.txt) on Qwen4. For BA use [mirror.txt](../verified-drafts/mirror.txt). Use [audit.txt](audit.txt) for the audit. Restart on both hosts before each pass. The model alias is part of the request hash.

~~~bash
case "$MODEL" in
  qwen4-*) tasks=experiments/verified-drafts/study.txt ;;
  *) tasks=experiments/fast-start/broad.txt ;;
esac
if [ "${ORDER:-AB}" = BA ]; then tasks=experiments/verified-drafts/mirror.txt; fi
native/build/draft-probe "$PORT" "$MODEL" qwen "$SEED" $(cat "$tasks")
~~~

<!-- loader-api -->
### API after switching the loader

Two fresh runs per model use the same verified draft. The control reads the whole weight blocks first. Then the deployed build loads only the required slices. Each pair matched on all 72 responses, including identical failures. Rates refer to 20 streams of 320 tokens. The final time column sums the 20 durations. All values exclude startup.

| Model | Median tok/s | First token, ms | Total, s | Smoke | Graded | Prior file |
| :-- | --: | --: | --: | --: | --: | :-- |
| [Qwen4 35B Uncensored](../paired-rows/previous/qwen4-35b-a3b-uncensored.json) | 129.02 → 128.72 | 67.78 → 67.84 | 50.26 → 50.11 | 3/4 | 30/48 | [JSON](previous/qwen4-35b-a3b-uncensored.json) |
| [Qwen4 35B A3B](../paired-rows/previous/qwen4-35b-a3b.json) | 122.11 → 122.14 | 68.56 → 68.21 | 50.35 → 50.08 | 3/4 | 27/48 | [JSON](previous/qwen4-35b-a3b.json) |
| [Qwen3.8 Flash Next Q4](../paired-rows/previous/qwen38-flash-next-q4.json) | 70.98 → 76.08 | 178.67 → 176.15 | 86.34 → 82.84 | 3/4 | 38/48 | [JSON](previous/qwen38-flash-next-q4.json) |

On Flash Q4, the change in median decode speed was +11.81% for the first ten prompts and −1.28% when repeated in reverse. Each build started once, with the control first. The loader reduces startup time. These two passes do not establish a sustained gain during generation.
<!-- /loader-api -->
