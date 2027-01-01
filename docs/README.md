# Start here

**[Русский](README.ru.md) · [Home](../README.md) · [Models](../MODELS.md) · [C++ & HIP](../PATCHES.md) · [Results](../RESULTS.md) · [Experiments](../LAB.md) · [Archive](../ARCHIVE.md)**

**Inspect the results locally** with step 1. **Run an accelerated model** with steps 1–4 on two matching Linux stations. The example uses Qwen4 35B A3B. Change its model and profile together for other configurations.

## 1. Build the client tools

Start at the repository root. You need a C++20 compiler, CMake 3.20+, Ninja, libcurl, OpenSSL and nlohmann/json. See [build dependencies](BUILD.md#linux-prerequisites) for the separate GPU engine requirements.

~~~bash
cmake -S native -B native/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build native/build --parallel 4
ctest --test-dir native/build --output-on-failure
native/build/pages --check
~~~

The last command recomputes the tables and graphics from the published measurements and checks local links. See [the comparison procedure](../experiments/engine-pairs/) to inspect one model without downloading weights.

## 2. Choose a model and a profile

The model ID identifies files under [models](../MODELS.md). The profile ID selects the patch sequence in [the source map](../PATCHES.md). Check the weights, draft model and context on the model page. Each host has its own memory. Files present on both disks can supply different tensors to each GPU.

~~~bash
model=qwen4-35b-a3b
profile=qwen4-gufo-pair
export ROOT="$HOME/strix-data"
native/build/prepare --profile "$profile" --check
native/build/weights plan "$model" "$ROOT"
~~~

The first command validates local patch inputs. The last prints a download plan. Check space on both disks and follow the [weight instructions](WEIGHTS.md#pinned-downloads), including [Qwen4 tool draft conversion](WEIGHTS.md#qwen4-tool-draft). Keep weights outside the source tree.

## 3. Prepare the same sources on both hosts

Run the following on both stations in the same shell as step 2. Use a new directory on each. Preparation checks pinned revisions, applies dependencies and verifies the patched files. For GLM and other engines use [the full build instructions](../experiments/verified-drafts/README.md#prepare-the-accelerated-engines).

~~~bash
export SRC_DIR="$PWD/work/$profile"
export BUILD_DIR="$PWD/build/$profile"
native/build/prepare --profile "$profile" --out "$SRC_DIR"
bash tools/build.sh gufo-rx4
~~~

The profile already includes its patches. Manual patch commands in individual studies recreate earlier builds. Applying those same patches again will fail.

## 4. Start and verify the pair

Use [the run guide](RUN.md) to check the USB4 link, local addresses and data on each host. Follow the [Qwen4 recipe](../models/qwen4-35b-a3b/) with the accelerated build paths. A coordinates the HTTP session and B runs the peer. Keep the service on an isolated network.

After [setting up the link, token and tunnel](RUN.md#2a-gufo-and-muse), preview the two commands in the same shell as step 3. Use the local device in `RAIL`. Set `ROLE=rank0` on A and `ROLE=rank1` on B. Check the build path and `line8` on both hosts.

~~~bash
ROLE=rank0  # rank1 on B
native/build/launch "$model" "$ROLE" --root "$ROOT" --rail "$RAIL" \
  --build "$BUILD_DIR" --read-ahead line8
~~~

To start, append `--run` to the launch command. Start rank 0 first and then rank 1. Keep both running. Use another terminal for the smoke test.

On A, use the model ID returned by the service. The example uses the Qwen4 preset on port 8080. The profile ID selects the source tree. Use a fresh output file for every run.

~~~bash
curl --fail --silent --show-error http://127.0.0.1:8080/v1/models
native/build/bench --model qwen4-35b-a3b --family qwen --port 8080 --suite smoke --out qwen4-smoke.jsonl
~~~

[API benchmark](../experiments/verified-drafts/api/README.md#repeat-the-chart-test) · [Matched builds](../experiments/verified-drafts/README.md#compare-two-builds) · [Client tools](../native/)
