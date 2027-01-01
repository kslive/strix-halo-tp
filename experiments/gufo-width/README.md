# Choosing how much DFlash2 work to verify

**[Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

[Qwen4 35B](../../models/qwen4-35b-a3b/) · [Uncensored](../../models/qwen4-35b-a3b-uncensored/) · [Source diff](width.patch) · [Measurements](runs.json)

This experiment changes how many proposed tokens go to the target verifier. The target still decides which tokens to accept. Only rank 0 uses the extra policy.

- **Reference** uses the measured preset with `GUFO_MS_TP_TABLE=0r`.
- **100** supplies a table measured on this hardware and uses the estimated token rate.
- **180** fits a smooth cost curve and uses 80% of the estimated rate. The option number encodes both choices.

## What happened

Each row uses the same ten 320-token prompts twice, in forward and reverse order. Both nodes were in use for each generation. The 24 strict checks in each quality column were run separately. These comparisons use a fresh reference run and may differ from the main table.

| Variant | Policy | Median tok/s | Pooled tok/s | Standard / 24 | Thinking / 24 |
| :-- | :-- | --: | --: | --: | --: |
| Standard | Reference | 116.50 | 124.15 | 6 | 21 |
| Standard | 100 | 114.46 | 124.37 | 6 | 21 |
| Standard | 180 | 118.61 | 122.13 | 6 | 21 |
| Uncensored | Reference | 119.24 | 123.36 | 8 | 22 |
| Uncensored | 100 | 121.12 | 125.93 | 8 | 22 |
| Uncensored | 180 | 117.95 | 123.16 | 8 | 22 |

On Standard, the higher median with 180 came at a cost in pooled throughput. On Uncensored, 100 gained 1.58% in median rate and 2.08% in pooled rate. The regular presets still select the reference verifier.

## Uncensored repeat

We ran policy 100 first, then the reference. The same 20 speed prompts and 48 separate grading checks ran in each trial.

| Variant | Policy | Median tok/s | Pooled tok/s | Standard / 24 | Thinking / 24 |
| :-- | :-- | --: | --: | --: | --: |
| Repeat | Reference | 119.91 | 125.74 | 8 | 22 |
| Repeat | 100 | 120.06 | 125.89 | 8 | 22 |

Policy 100 was quicker on **12 of 20** responses. The median gain shrank to **0.13%** and the pooled gain to **0.12%**. All 48 pass/fail decisions matched. At this scale we cannot distinguish the gain from variation between runs.

## Reproduce

Use the [build guide](../../docs/BUILD.md) and a fresh checkout. For Standard use `gufo-rx4`. For Uncensored use `gufo`. Keep that transport the same on both hosts. Apply the following extra diff to the prepared Gufo source on A **before** building A. B uses the regular build for the chosen variant.

```bash
engine=gufo-rx4
git -C "work/$engine" apply --check "$PWD/experiments/gufo-width/width.patch"
git -C "work/$engine" apply "$PWD/experiments/gufo-width/width.patch"
bash tools/build.sh "$engine"
```

Follow the [launch guide](../../docs/RUN.md) and add `--experimental-width 100` or `--experimental-width 180` to the rank 0 command. For the control, omit this flag on the unmodified public build. Run `native/build/bench` with `--suite speed` and `--suite quality` for each variant. Keep output files separate.

To recheck the published summary offline, run `native/build/report gufo-width`.
