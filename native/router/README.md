# C++ loopback router

**[Home](../../README.md) · [Native tools](../README.md) · [Setup](../../docs/README.md) · [Models](../../MODELS.md) · [C++ & HIP](../../PATCHES.md) · [Experiments](../../LAB.md)**

[Quick start](#quick-start) · [Request path](#request-path) · [Paired measurement](../../experiments/stream-languages/#router-pair) · [Tests](tests/serve.cpp)

One API queues requests to local inference servers and grants one active slot at a time. Both JSON and streaming requests use the same queue. The two GPU ranks stay inside the inference engine. Requests never split into separate answers.

This is the portable core of the station router. The queue, stream forwarding, request parsing and GPU lock come from the deployed implementation. This build binds and connects on loopback only. Host inventories, service supervision, device setup and coordination with other applications stay outside the release. The [paired measurement](../../experiments/stream-languages/#router-pair) used the integrated services.

## Quick start

Start with the [native build prerequisites](../) and Boost.Beast headers. We tested Boost 1.90. Set `STRIX_BOOST_INCLUDE_DIR` to the directory containing `boost/` when it is outside the default search paths.

~~~sh
cmake -S native -B native/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSTRIX_ROUTER=ON
cmake --build native/build --parallel 4
ctest --test-dir native/build -R router_ --output-on-failure
~~~

Run the following from the repository root in a shell you control. The example uses an already running local inference server on port 8080. Replace `local` with its exact model ID from `/v1/models`. The pattern is an ECMAScript regular expression matched against the whole ID. Escape regex characters in the JSON string. The engine should expose `/health` and an array of slots with `is_processing` at `/slots`. Adjust those settings to your engine before probing.

~~~sh
umask 077
state=$(mktemp -d)
state=$(cd "$state" && pwd -P)
cat > "$state/router.json" <<EOF
{
  "lock_path": "$state/gpu",
  "max_queue": 8,
  "models": {
    "example": {
      "base_url": "http://127.0.0.1:8080",
      "upstream_model_pattern": "local",
      "idle_path": "/slots"
    }
  }
}
EOF
router=native/build/router/station-router
"$router" --config "$state/router.json" --check
"$router" --config "$state/router.json" --probe
"$router" --config "$state/router.json" --port 18080
~~~

`--check` validates the configuration and readiness files offline. `--probe` also checks the running model on every configured endpoint. Neither starts a model. Keep the final command running. In another shell, try one request.

~~~sh
curl -fsS --noproxy '*' http://127.0.0.1:18080/status
curl -fsS --noproxy '*' -N http://127.0.0.1:18080/v1/chat/completions \
  -H 'Content-Type: application/json' \
  -d '{"model":"example","messages":[{"role":"user","content":"Reply with OK."}],"stream":true,"max_tokens":24}'
~~~

Use a private directory for state and reuse the same absolute lock path across routers sharing a GPU. The router updates a recovery marker next to this file. Keep both in place until the engine is idle. Stop the foreground process with Ctrl-C after requests finish.

## Request path

1. [Parsing](src/ask.cpp) finds the root model ID and rejects ambiguous fields. [The HTTP codec](src/codec.cpp) handles fixed-length and chunked messages.
2. [The router](src/router.cpp) queues one job per request. A file lock serializes access across cooperating processes. A full waiting queue returns HTTP 429.
3. [Readiness checks](src/backend.cpp) confirm health and the advertised model ID. By default an offline model returns HTTP 503. Set `health_path` to null to use only the model check. For reliable cancellation recovery, configure a working `idle_path`.
4. [Forwarding](src/forward.cpp) changes the root model ID in the request and preserves nested tool arguments. A dropped client releases the queue after the upstream settles. A stream missing its terminal marker is incomplete.
5. `/health` shows router availability. `/v1/models` lists configured aliases. `/status` reports the observed model, queue, current job and last generation timings. A profile can have all its files present while the engine is offline.

### Optional service commands

The default example never executes a management command. A trusted local config can set a per-model `start` array and a global `stop` array. The executable must be an absolute path, followed by individual arguments. [The command runner](src/execute.cpp) uses a bounded timeout. Use only commands you have inspected, and run as a regular user. The router accepts requests from other processes on the same host without authentication. Avoid enabling commands on a shared machine.

### Measurements

[Reproduce a two-router comparison](../#compare-two-routers) or [inspect the DeepSeek timing rows](../../experiments/stream-languages/router-pair.json). The measured C++ router reached 39.41 tok/s. The previous router reached 39.55 tok/s on the same model. We use this implementation for its control over request handling and shutdown. The inference gains from [DSpark and the loader](../../experiments/deepseek-load/) have separate measurements.
