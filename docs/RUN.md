# Running the two stations

**[Home](../README.md) · [Setup](README.md) · [Models](../MODELS.md) · [Build](BUILD.md) · [Weights](WEIGHTS.md) · [C++ & HIP](../PATCHES.md) · [Results](../RESULTS.md)**

[Link checks](#1-check-the-link-and-data) · [Gufo and Muse](#2a-gufo-and-muse) · [Laguna](#2b-glm-53-flash) · [Smoke test](#3-check-one-answer-before-benchmarking) · [Archived RPC](#2c-qwen-397b-and-minimax)

The recipes here are for one model at a time on two isolated Linux hosts. **A** is the coordinator, **B** the other station. On A the HTTP server listens on loopback port 8080 for the standard presets. DeepSeek and selected experiments use port 19561. Send one stream at a time. Stop both ranks before switching models. The launcher runs in the foreground and performs no installation or service changes.

**Using a tuned profile?** Keep the connection setup below. For an [accelerated build](README.md), use its own build directory and the serving flags from the [model page](../MODELS.md). For the earlier read-ahead test, follow **Reproduce the read-ahead test on both hosts** on that page. Omitting `--read-ahead` selects the original preset for that option. Use matching builds and settings on the two ranks.

Build the [binaries](BUILD.md) on each host and follow the [weight layouts](WEIGHTS.md). Replace the example device names with the local names on that host. Use a private, local filesystem for inputs and run the commands from the repository root. The following shell examples assume Bash.

| Engine | Host A | Host B | Model examples |
| :-- | :-- | :-- | :-- |
| Gufo RX4 + HIP | rank0 | rank1 | [Qwen4 35B](../models/qwen4-35b-a3b/), [Flash Next Q2](../models/qwen38-flash-next-q2/), [Flash Next Q4](../models/qwen38-flash-next-q4/) |
| Gufo RX4 + DSpark | rank0 | rank1 | [DeepSeek V4.1 Flash](../models/deepseek-v41-flash/#run-it) · port 19561 |
| Gufo + HIP | rank0 | rank1 | [Qwen4 Uncensored](../models/qwen4-35b-a3b-uncensored/), [Qwen3.8 27B](../models/qwen38-27b/), [Muse](../models/muse-glimmer-15-30b/) |
| Laguna + HIP | rank0 | rank1 | [GLM-5.3 Flash](../models/glm53-flash/) |

<details>
<summary>Archived configurations · GLM-5.4, Qwen3.5 397B and MiniMax</summary>

[Measurements and limitations](../ARCHIVE.md)

| Engine | Host A | Host B | Model examples |
| :-- | :-- | :-- | :-- |
| llama.cpp + Vulkan | rpc0 and http | rpc1 | [Qwen3.5 397B](../models/qwen35-397b-a17b/), [MiniMax M3.1 Flash](../models/minimax-m31-flash/) |
| llama.cpp GLM-5.4 | rpc0 + http | rpc1 | [GLM-5.4, weights on A only](../models/glm54-pair/#start-one-session) |

</details>

## 1. Check the link and data

Use an isolated, trusted interconnect. The handshake authenticates the peer. RDMA data is not encrypted. Never expose the peer listeners or RPC processes to an untrusted network. Verify the SSH host keys independently before transferring anything.

~~~bash
umask 077
export ROOT="$HOME/strix-data"
export MODEL=qwen4-35b-a3b
mkdir -p "$ROOT/conf"
ibv_devices
ibv_devinfo
ip -6 -br address show scope link
ulimit -l
export RAIL=rdma0                       # example only, use the local active verbs device
native/build/weights verify "$MODEL" "$ROOT"
native/build/weights paths "$MODEL" "$ROOT"
~~~

The measured hardware uses port 1 and GID index 1. Check that the selected port and GID match the peer on the same link. The user must have permission to access the GPU and pin RDMA buffers. The lab allowed 2 GiB of locked memory per process. Choose a free pair of machines with ample shared-memory headroom. Abort the run if either starts swapping.

Every command below can be inspected first by **omitting** `--run`. Dry runs require no model files. Actual launches check file sizes and private key permissions. Run the full hash checks above when provisioning the files.

## 2a. Gufo and Muse

For **DeepSeek**, follow the private token setup below, then use the [DeepSeek launch arguments](../models/deepseek-v41-flash/#run-it) with the dedicated `build/ds-combined` directory. See the [transfer patch](../experiments/deepseek-overlap/#reproduce) for other configurations. The generic launch lines below use the default build tree.

Choose the [matching build](BUILD.md#two-gufo-transports) for both hosts. The two ranks use the same private 64-byte token. Use a fresh path in a private directory on each host. Generate the token only on A, transfer it over authenticated SSH, then check on B that it is owned by the calling user and mode 600. Use the SSH alias for B in place of NODE_B. The example assumes the default data directory on both hosts.

~~~bash
# A, once per pair. Start with empty conf directories.
(
  set -eC
  umask 077
  openssl rand 64 > "$ROOT/conf/tp.token"
  test "$(wc -c < "$ROOT/conf/tp.token")" -eq 64
  ssh -T NODE_B 'set -eC
    umask 077
    cd strix-data/conf
    cat > tp.token
    test "$(wc -c < tp.token)" -eq 64
    test "$(stat -c %a tp.token)" = 600' < "$ROOT/conf/tp.token"
)
~~~

On B, create a private control tunnel to A. Keep it open for the entire run. The server and forwarded listeners stay on loopback.

~~~bash
# B, terminal 1
ssh -N -T -o ExitOnForwardFailure=yes \
  -L 127.0.0.1:29761:127.0.0.1:29761 \
  -L 127.0.0.1:29762:127.0.0.1:29762 \
  -L 127.0.0.1:29763:127.0.0.1:29763 NODE_A
~~~

~~~bash
# A
native/build/launch "$MODEL" rank0 --root "$ROOT" --rail "$RAIL" --run
# B, terminal 2, once A is listening
native/build/launch "$MODEL" rank1 --root "$ROOT" --rail "$RAIL" --run
~~~

The bootstrap setting in the preset is TCP. Check the runtime logs for the negotiated tensor data path. Extra SSH forwarding overhead can change throughput. The same procedure covers Gufo’s integrated Muse extension and both Qwen4 variants.

For **DeepSeek V4.1 Flash**, add `--branch-cache 1` on both ranks to keep up to 1 GiB of extra conversation state per process in RAM. The option is off by default. See [measurements, memory checks and replay commands](../experiments/dialogue/README.md#return-to-a-branch-with-1-gib).

For **Muse Glimmer 1.5** use the [two-build instructions](../experiments/dialogue/README.md#return-to-a-branch-with-1-gib) to test early edits. Set `--defer-short-forks` during preparation and use `--read-ahead stride-draft --branch-cache 1` at launch on both hosts.

For **Flash Next**, see the [two-build check](../experiments/dialogue/README.md#flash-next-with-2-gib). Use `--defer-short-turns` during preparation and `--branch-cache 2` at launch. Match the read settings on both hosts for **Q2** (`qwen-fast-pair`, `--read-ahead line6`), **Q4** (`qwen-quality-pair`, `--read-ahead width-fixed`).

## 2b. GLM-5.3 Flash

Laguna uses two inherited Unix sockets for control and RDMA initialization. Have a private, short path for the sockets on each node. A creates its listeners when the launcher starts. On B, use the **absolute path on A** for the forward destinations. OpenSSH must permit Unix socket forwarding. Do not copy sockets from the other station.

~~~bash
# A
export MODEL=glm53-flash
native/build/launch "$MODEL" rank0 --root "$ROOT" --rail "$RAIL" --run
~~~

~~~bash
# B, terminal 1, after A reports both listeners
mkdir -m 700 -p "$ROOT/sockets"
export SOCKETS_A=/absolute/path/on/A/strix-data/sockets
ssh -N -T -o ExitOnForwardFailure=yes \
  -L "$ROOT/sockets/link.sock:$SOCKETS_A/link.sock" \
  -L "$ROOT/sockets/control.sock:$SOCKETS_A/control.sock" NODE_A
~~~

~~~bash
# B, terminal 2
export MODEL=glm53-flash
native/build/launch "$MODEL" rank1 --root "$ROOT" --rail "$RAIL" --run
~~~

The launchers pass the connected descriptors to the patched engine. Start B within three minutes of A. If an earlier SSH session left a socket behind, first confirm that the old session has ended. A new private directory with the matching forward destinations and `--sockets` avoids reusing stale paths.

## 2c. Qwen 397B and MiniMax

These are [archived RPC configurations](../ARCHIVE.md). For the separate GLM-5.4 recipe, see [its launch instructions](../models/glm54-pair/#start-one-session).

For MiniMax, only the HTTP process on A loads the draft. Both RPC processes use the same target shards. The default uses DSpark with two proposals. To [repeat the comparison](../models/minimax-m31-flash/#which-draft-to-use), pass `--minimax-draft dflash2` to the HTTP command after preparing the alternative draft on A.

Build the matching Vulkan variant on **both** stations. The RPC server on A is local only. B accepts mutually authenticated TLS from A over a single selected IPv6 link-local interface. Both machines need identical model files in their local data roots. The process starts in that root because the expert index uses relative paths.

Use a separate short-lived key pair on each host. Run the following in a fresh private configuration directory, once per host. Retain the private key only on the machine that created it.

```bash
# Both hosts, using a distinct host identity on each
(
  set -eu
  umask 077
  cd "$ROOT/conf"
  test ! -e host.key && test ! -e host.pem || exit 1
  openssl req -new -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 \
    -noenc -days 7 -subj '/CN=strix-tp' \
    -addext 'basicConstraints=critical,CA:FALSE' \
    -addext 'keyUsage=critical,digitalSignature' \
    -addext 'extendedKeyUsage=serverAuth,clientAuth' \
    -keyout host.key -out host.pem
  openssl x509 -in host.pem -noout -fingerprint -sha256
)
```

Exchange only the public certificates. Verify each peer fingerprint against the other station’s display before proceeding.

```bash
# On A
scp NODE_B:strix-data/conf/host.pem "$ROOT/conf/peer.pem"
# On B
scp NODE_A:strix-data/conf/host.pem "$ROOT/conf/peer.pem"
# Both
openssl x509 -in "$ROOT/conf/peer.pem" -noout -fingerprint -sha256
```

Qwen uses local port 51322 and peer ports 51323 and 52323. MiniMax uses 51372, 51373 and 52373 respectively. The logical loopback addresses in the presets select the authenticated transport in the patched code. Keep the port numbers and device order unchanged. Use each node’s real interface and link-local addresses **without** a zone suffix. The example addresses below are placeholders.

```bash
# Both hosts, in each terminal, with LOCAL and PEER reversed on B
export MODEL=qwen35-397b-a17b           # or minimax-m31-flash
# Use the link-local addresses of the chosen interface on each host.
read -r -p "Local network interface > " NIC
read -r -p "Local link-local IPv6 address > " LOCAL
read -r -p "Peer link-local IPv6 address > " PEER
pair=(--root "$ROOT" --rail "$RAIL" --nic "$NIC" --local "$LOCAL" --peer "$PEER")
# B
native/build/launch "$MODEL" rpc1 "${pair[@]}" --run
# A, terminal 1
native/build/launch "$MODEL" rpc0 "${pair[@]}" --run
# A, terminal 2, after both RPC servers are up
native/build/launch "$MODEL" http "${pair[@]}" --run
```

The two RPC processes and the coordinator need to stay alive. These presets read validated local slices directly. Optional machine-specific warm-start packs are omitted. Cold loading can take appreciably longer than the warm decode rate suggests.

## 3. Check one answer before benchmarking

Run on A once the model is loaded. Check `MODEL` against the server response and select the matching family from the model page. Use fresh output filenames for repeated trials.

```bash
export FAMILY=qwen                      # qwen, muse, glm, minimax or deepseek
PORT=8080
if [ "$FAMILY" = deepseek ]; then PORT=19561; fi
curl --fail --silent --show-error "http://127.0.0.1:$PORT/v1/models"
native/build/bench --model "$MODEL" --family "$FAMILY" --port "$PORT" --suite smoke --out "$ROOT/smoke.jsonl"
native/build/bench --model "$MODEL" --family "$FAMILY" --port "$PORT" --suite speed --out "$ROOT/speed.jsonl"
native/build/bench --model "$MODEL" --family "$FAMILY" --port "$PORT" --suite quality --out "$ROOT/quality.jsonl"
```

Check both GPU activity counters, the server logs and the finish reasons. A short control response is useful for checking the route. It cannot establish sustained speed. On MiniMax, also check time to visible text and the reasoning budget. See the [benchmark notes](../RESULTS.md#method) for what is counted.
