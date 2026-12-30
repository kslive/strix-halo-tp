# Current two-station API retest

The [main chart](../../../README.md#models) uses the median of the per-answer rates in these snapshots. The single-host reference is unchanged. For the controlled benchmark of code, tools and prose, see [verified drafts](../). Timings across different measurement dates can drift. Use the matched controls for estimates of the patch effect.

## Measurement

Run the installed engine on an isolated loopback port with the same weights, two-station split, prompt template, context size and read-ahead profile. Use one client at a time. Start a fresh engine for each model, warm it up once, then run the speed, smoke and quality suites in order. The API stream excludes OMP startup, routing and the client network. Cache hits remain in the data.

Each speed request uses temperature zero, reasoning off and a 320-token output. The ten prompts also run in reverse order except on Muse, which uses only the reverse pass. Decode speed is 319 divided by the time between the first and last token events. The four smoke checks and 48 quality checks include failures. The acceptance check compares the output hash, length, finish reason, reasoning length and verdict to the previous [read-ahead snapshot](../../read-ahead/runs.json). It does not imply correctness on untested prompts.

## Replay

From the repository root, build the [native tools](../../../docs/BUILD.md). Replace the port and use the exact model alias in its snapshot. The family is `qwen`, `glm` or `muse`. The set number identifies a run and does not change these fixed prompts.

```sh
dir=experiments/verified-drafts/api
native/build/draft-probe 8080 qwen4-gufo-pair qwen 78 $(cat "$dir/current.txt")
native/build/draft-probe 8080 glimmer-pair muse 78 $(cat "$dir/muse.txt")
native/build/pages --check
```

Each JSON file contains a model ID, serving alias, profile and three suites. Each row has the task name, prompt tokens, generated tokens, first and last event in seconds, finish reason, output SHA-256, verdict and reasoning character count. Parallel arrays hold the cached token counts and SHA-256 digests of the request body and reasoning. The page generator rebuilds the requests from the public fixtures and rejects an incomplete suite, a changed request or a different answer. Historical tuning charts continue to use their original data.
