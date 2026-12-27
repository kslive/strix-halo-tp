"""Compute selected MiniMax M3.1 tensor payloads. This does not measure DRAM traffic."""
import json
from collections import Counter
import math
from pathlib import Path
import struct
import sys


HERE = Path(__file__).resolve().parent


def group(key):
    if key == "output.weight":
        return "output head"
    if key == "token_embd.weight":
        return "embedding"
    if key.startswith("indexer."):
        return "indexer"
    if "_exps." in key:
        return "routed experts"
    if "_shexp." in key:
        return "shared experts"
    if key in ("attn_k.weight", "attn_q.weight", "attn_v.weight", "attn_output.weight"):
        return "attention"
    if key == "ffn_gate_inp.weight":
        return "router"
    if key in ("ffn_gate.weight", "ffn_down.weight", "ffn_up.weight"):
        return "dense FFN"
    if key.endswith("_norm.weight") or key.endswith(".bias"):
        return "norm and bias"
    raise ValueError(f"unclassified tensor: {key}")


def payload(manifest):
    meta = manifest["metadata"]
    experts = meta["minimax-m3.expert_count"]
    active = meta["minimax-m3.expert_used_count"]
    formats = {kind: (b, k) for kind, name, b, k in manifest["formats"]}
    totals, selected = Counter(), Counter()
    tensor_count, changed, changed_bytes = 0, 0, 0
    for name, kind, *dims, copies in manifest["shapes"]:
        group_name = group(name)
        tensor_count += copies
        per_block, width = formats[kind]
        if dims[0] % width or copies < 1:
            raise ValueError("invalid shape or block size")
        size = math.prod(dims) // width * per_block * copies
        totals[group_name] += size
        if group_name == "routed experts":
            if dims[-1] != experts or size % experts:
                raise ValueError("unexpected expert layout")
            size = size // experts * active
        elif group_name == "embedding":
            size //= dims[1]
        selected[group_name] += size
        if group_name in ("dense FFN", "shared experts", "attention") and kind == 14:
            changed += copies
            changed_bytes += size
    if (tensor_count, sum(totals.values())) != (1191, 175442135040):
        raise ValueError("count and size must match the pinned loader")
    if (changed, changed_bytes) != (411, 8211087360):
        raise ValueError("unexpected replacement set")
    return totals, selected, changed_bytes


def inventory(path):
    # Only meant for the pinned, hash-verified GGUF v3 files. Skip tokenizer payloads.
    types = ("B", "b", "H", "h", "I", "i", "f", "?", None, None, "Q", "q", "d")
    limit = min(path.stat().st_size, 64 << 20)
    with path.open("rb") as stream:
        def take(size):
            if size > limit - stream.tell():
                raise ValueError("header exceeds bound")
            buf = stream.read(size)
            if len(buf) != size:
                raise ValueError("short header")
            return buf

        def number(kind):
            code = "<" + kind
            return struct.unpack(code, take(struct.calcsize(code)))[0]

        def text():
            length = number("Q")
            if length > 1024:
                raise ValueError("unexpected key length")
            return take(length).decode()

        def skip(size):
            if size > limit - stream.tell():
                raise ValueError("metadata exceeds bound")
            stream.seek(size, 1)

        def skip_values(tag, count):
            if tag == 8:
                for _ in range(count):
                    skip(number("Q"))
            elif tag < len(types) and types[tag]:
                skip(count * struct.calcsize("<" + types[tag]))
            else:
                raise ValueError("unsupported metadata")

        if take(4) != b"GGUF" or number("I") != 3:
            raise ValueError("expected GGUF v3")
        tensors, fields = number("Q"), number("Q")
        if tensors > 1191 or fields > 8192:
            raise ValueError("unexpected counts")
        for _ in range(fields):
            text()
            kind = number("I")
            if kind == 9:
                kind, length = number("I"), number("Q")
                if length > 5_000_000:
                    raise ValueError("metadata array too long")
                skip_values(kind, length)
            else:
                skip_values(kind, 1)
        for _ in range(tensors):
            name = text()
            n = number("I")
            if not 1 <= n <= 4:
                raise ValueError("unexpected rank")
            dims = tuple(number("Q") for _ in range(n))
            kind = number("I")
            skip(8)
            key = name.split(".", 2)[-1] if name.startswith("blk.") else name
            yield key, kind, *dims


def verify_files(root, manifest):
    shapes = Counter()
    files = sorted(root.glob("MiniMax-M3.1-Flash-UD-IQ3_S-*-of-00005.gguf"))
    if len(files) != 5:
        raise ValueError("expected five verified GGUF shards")
    for f in files:
        shapes.update(inventory(f))
    if shapes != Counter({tuple(s[:-1]): s[-1] for s in manifest["shapes"]}):
        raise ValueError("tensor inventory differs")
    print("Verified tensor inventory for all five shards")


def main():
    data = json.loads((HERE / "inventory.json").read_text())
    if len(sys.argv) > 2:
        raise SystemExit("usage: footprint.py [DIRECTORY_WITH_5_SHARDS]")
    if len(sys.argv) == 2:
        verify_files(Path(sys.argv[1]), data)
    total, selected, q6 = payload(data)
    for k in sorted(total, key=selected.get, reverse=True):
        print(f"{k:16} {total[k]:>16,} total bytes  {selected[k]:>15,} selected bytes")
    print(f"All tensors {sum(total.values()):,} bytes")
    print(f"Selected payload with all listed operations {sum(selected.values()):,} bytes")
    print(f"411 matrices, Q6_K {q6:,} bytes, Q4_0 {q6//210*8*18:,} bytes")
    print("Single token, one embedding row, all indexers, four experts per routed layer.")
    print("Excludes KV cache, activations, replication, memory reuse and speculative batches.")


if __name__ == "__main__":
    main()
