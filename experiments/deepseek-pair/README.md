# DeepSeek V4.1 Flash · two Radeon 8060S GPUs

**[Русский](README.ru.md) · [Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

[Deployment check](#deployment-check) · [Where a cycle spends time](#where-a-cycle-spends-time) · [Choosing the draft width](#choosing-the-draft-width) · [Joining two tensors in one launch](#joining-two-tensors-in-one-launch) · [Reproduce](#reproduce)

[Model](../../models/deepseek-v41-flash/) · [Timings](throughput.json) · [HIP events](phases.json) · [Build](#reproduce) · [Long answers and kernel tests](../deepseek-projections/)

[Current API results](../../models/deepseek-v41-flash/) · [Follow-up tests](../deepseek-overlap/)

The earlier C++ route reached **39.54 tok/s median** across 20 answers. It cleared 50 tok/s on seven of eight coding answers and none of twelve prose answers. The [original 1M control](../../models/deepseek-v41-flash/speed-1m.json) reached 38.35 tok/s. The [model table](../../RESULTS.md#one-stream-on-two-machines) shows the later [deployment](../verified-drafts/api/deepseek-v41-flash.json). This repeat used the same weight split, 1,048,576-token window and greedy prompts. The actual prompts were short.

## Deployment check

<!-- current -->
| Mode | Median | Overall | Code | Prose | Wins | Change |
| :-- | --: | --: | --: | --: | --: | --: |
| `candidate` | 38.98 | **42.43** | 59.00 | 35.73 | — | — |
| `deployed` | 39.54 | **42.90** | 58.73 | 36.36 | 12/20 | +1.12% |
<!-- /current -->

The isolated candidate and the deployed build both use the [sliced loader](../deepseek-load/) and the ordinary receive policy. The obsolete experimental Rust flag reader is absent. Gufo retains its own upstream dependencies. Both runs returned 20/20 byte-identical answers against the earlier [C++ API run](../serving/). The two machines reached 70 and 67 °C during the deployed run. The counters showed no lost receive frames across four active lanes.

Every table reports tokens per second. The median gives each answer equal weight. Overall, code and prose use total decoded tokens after the first token divided by the corresponding total decode time. Wins count faster matched answers. Change compares overall rates within one table. A different process start can move the numbers, even with no kernel changes.

## Where a cycle spends time

![Mean verification time on each GPU by row count](../../assets/ds-cycle-vdd5b88c053b0.svg)

<!-- cycles -->
| Rows | Cycles | A total | A experts | B total | B experts |
| --: | --: | --: | --: | --: | --: |
| 1 | 15 | 38.50 | 8.02 | 43.69 | 7.96 |
| 2 | 42 | 47.46 | 12.23 | 47.81 | 12.21 |
| 3 | 31 | 54.90 | 16.76 | 57.55 | 16.75 |
| 4 | 18 | 61.32 | 20.36 | 65.98 | 20.36 |
| 5 | 8 | 68.53 | 24.60 | 69.13 | 24.58 |
| 6 | 17 | 74.82 | 28.76 | 75.24 | 28.71 |
| All | 131 | 54.93 | 16.84 | 57.00 | 16.81 |
<!-- /cycles -->

Times are milliseconds per verification cycle. A row is the anchor or a draft being checked. Six rows means checking five draft tokens alongside the anchor. The two ranks run concurrently. The green segment combines the routed gate/up and down stages. Orange combines the two attention output projections. On A the expert stages averaged 16.84 ms out of 54.93 ms.

The [instrumentation](stages.patch) uses [HIP events](strix_stage.hpp) on both ranks. It records the first three eligible cycles at each width and then every eleventh. Each of the 131 paired samples has 607 marks per rank. Each interval ends at the named marker. Synchronization and waiting for the peer can contribute to these times. CPU intervals overlap GPU work. The profiled pass is excluded from all speed comparisons.

## Choosing the draft width

<!-- width -->
| Mode | Median | Overall | Code | Prose | Wins | Change |
| :-- | --: | --: | --: | --: | --: | --: |
| `policy-0` | 39.92 | **42.62** | 58.70 | 36.04 | — | — |
| `policy-1` | 40.18 | **42.97** | 58.57 | 36.49 | 6/10 | +0.82% |
| `policy-2` | 40.49 | **43.20** | 57.86 | 36.96 | 6/10 | +1.37% |
| `policy-3` | 33.70 | **36.70** | 55.24 | 29.99 | 0/10 | -13.88% |
| `policy-4` | 39.52 | **42.48** | 58.40 | 35.94 | 5/10 | -0.34% |
| `policy-5` | 40.40 | **43.02** | 58.19 | 36.65 | 6/10 | +0.94% |
<!-- /width -->

The [width patch](width.patch) uses [measured TP2 costs](strix_width.hpp) for greedy DSpark cycles with confidence scores. The target still verifies each token. Policy 0 keeps Gufo's estimator. Policy 1 maximizes expected output per cycle time. Policies 2 and 5 price an additional millisecond at 0.037 and 0.029 tokens. Policy 3 uses the full available draft. Policy 4 keeps at least two proposed tokens when available. Policies 1–5 also keep proposing a draft when the normal adaptive controller could skip a cycle.

Checking the longest draft every time cost **13.88%** overall. The first ten prompts favored policy 2 by 1.37%. The next comparison ran policy 2 first, then policy 0, each on both prompt orders.

<!-- verification -->
| Mode | Median | Overall | Code | Prose | Wins | Change |
| :-- | --: | --: | --: | --: | --: | --: |
| `verify-0` | 39.46 | **41.97** | 58.83 | 35.24 | — | — |
| `verify-2` | 39.99 | **43.11** | 58.13 | 36.77 | 14/20 | +2.71% |
<!-- /verification -->

Policy 2 won 14 of 20 comparisons and raised the overall rate by **2.71%**. The gain came from prose (+4.35%). Code lost 1.19%. All 20 outputs matched. We kept policy 0 on the deployed route pending a wider workload.

## Joining two tensors in one launch

<!-- transfer -->
| Mode | Median | Overall | Code | Prose | Wins | Change |
| :-- | --: | --: | --: | --: | --: | --: |
| `loader` | 39.52 | **42.29** | 58.03 | 35.82 | 4/10 | -0.67% |
| `dual-off` | 39.82 | **42.58** | 59.13 | 35.88 | — | — |
| `dual` | 39.35 | **41.96** | 58.46 | 35.32 | 2/10 | -1.44% |
| `dual+fast` | 39.81 | **42.61** | 58.54 | 36.06 | 4/10 | +0.07% |
| `fast` | 39.67 | **42.56** | 58.38 | 36.04 | 5/10 | -0.05% |
| `pin` | 38.36 | **42.22** | 59.37 | 35.40 | 5/10 | -0.85% |
| `dual+fast+pin` | 39.51 | **41.67** | 59.20 | 34.81 | 3/10 | -2.12% |
<!-- /transfer -->

The [HIP patch](dual.patch) joins two gather outputs in a single launch with 16-byte vectors. Unsupported layouts fall through to the existing code. The loader build ran `loader` and `pin`. The dual build ran the other rows. `dual-off` is its control. `fast` enables the existing single-output fast path and `pin` requests CPU pinning. Combining the two join paths changed the pooled rate by less than 0.1%. We left both disabled.

[Device test](check_join.cpp) on each GPU covered 476 cases, 28,649,792 words checked and 29 rejected configurations. [Policy test](check_width.cpp) covers 98,000 combinations plus invalid values.

## Reproduce

Use the [build prerequisites](../../docs/BUILD.md) and [weights](../../models/deepseek-v41-flash/weights.json). Start each overlay from a new RX4 directory. The script applies the loader and receive patches first. Build the same variant on each machine.

~~~bash
D=experiments/deepseek-pair
bash "$D/check.sh" --sanitizers
native/build/prepare --out work/ds-lab gufo-rx4 muse
G=work/ds-lab/gufo-rx4
bash "$D/apply.sh" "$G" stages
bash "$D/check.sh" --hip "$G"
SRC_DIR="$PWD/work/ds-lab" BUILD_DIR="$PWD/build/ds-lab" bash tools/build.sh gufo-rx4
~~~

Choose `loader` to reproduce the earlier deployment shown above. Choose `adaptive` to add just the width policy to the loader. The `dual`, `width` and `stages` overlays build on each other. The HIP test requires at least `dual` and an idle gfx1151. Set `ROCM_PATH` when needed. Use `--build-hip` to check compilation only.

Set the [usual two-rank parameters](../../models/deepseek-v41-flash/#run-it). Start rank0 before rank1. Example for width policy 2 on both hosts

~~~bash
native/build/pair deepseek-v41-flash "$RANK" --rail "$RAIL" --root "$ROOT" \
  --build "$PWD/build/ds-lab" --context 1048576 --read-slice 1 --ds-width 2 --run
~~~

Omit trial flags on the earlier deployment build. For the exchange trials use `--ds-join off|dual|fast|both|pin|all`. `both` combines both joins and `all` also pins workers. Use `--ds-profile` with the stages build and normal width policy for sampled `ST_CLOCK` records. These flags belong to the launcher. Always pass the same options on each host.

Run the [speed suite](../../docs/RUN.md) on rank0, family `deepseek`. The initial sweeps used one warm-up and ten requests. The repeat used a warm-up, ten requests and their reverse. Each measured answer reaches 320 tokens. Trials restart the model and exclude warm-up. The [C++ verifier](../../native/src/ds_pair.cpp) checks the structure and recomputes rates and the chart from numeric intervals. Matching counts were recorded locally. The repository excludes response bodies and station logs.
