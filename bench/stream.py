#!/usr/bin/env python3
"""Measure a single stream at a time on a local OpenAI-compatible endpoint."""
import argparse
import http.client
import json
from pathlib import Path
import statistics
import time
import spotcheck

P = json.loads(Path(__file__).with_name("prompts.json").read_text())
FIXED = list(P["fixed"])


def settings(family, thinking, budget):
    if family == "minimax":
        if thinking:
            return dict(reasoning_effort="max", chat_template_kwargs={"reasoning_effort": "max"})
        return dict(reasoning_effort="low", chat_template_kwargs={"reasoning_effort": "low"},
                    reasoning_budget_tokens=budget)
    if thinking:
        return dict(chat_template_kwargs={"enable_thinking": True}, reasoning_effort="low")
    if family == "glm":
        return dict(reasoning_effort="low", reasoning_budget_tokens=0)
    return dict(chat_template_kwargs={"enable_thinking": False})


def q397_tasks(screen=False):
    """Order after warm-up for the paired 397B experiments."""
    if screen:
        return FIXED.copy()
    keys = list(spotcheck.prompts())
    extra = ["tool", "calc", "schema", "caps", "think_calc", "ctx_620", "ctx_620"]
    return FIXED + FIXED[::-1] + extra + keys + ["think_" + k for k in keys]


def records():
    rows = (f"{i:05d} value {((i*787+761)%1000000):06d}\n" for i in range(620))
    return ("Read this sequence of numbered records. Find the code for record 417. "
            "Return just the code, nothing else.\n" + "".join(rows)
            + "Question: what is the code for 417? Return only the digits.")


def request(model, family, task, budget=128, *, q397=False):
    thinking = task.startswith("think_")
    key = task.removeprefix("think_")
    limit = 320
    if key == "warm":
        prompt, limit = P["warm"], 26
    elif q397 and key == "ctx_620":
        prompt = records()
    elif key in P["fixed"]:
        prompt = P["fixed"][key]
    elif key in P["test"]:
        prompt, limit = P["test"][key], 256
    else:
        prompt, limit = spotcheck.prompts()[key], 1024 if thinking else 112
    if family == "minimax":
        limits = {"warm": 128, "tool": 768, "schema": 768, "calc": 1024, "caps": 512}
        limit = limits.get(key, 1024 if key.startswith("spot_") else limit)
    if q397:
        if family != "qwen":
            raise ValueError("the 397B benchmark requires Qwen settings")
        limits = {"tool": 210, "calc": 160, "schema": 128, "caps": 128}
        limit = 1024 if thinking else limits.get(key, limit)
    body = dict(model=model, messages=[dict(role="user", content=prompt)], stream=True,
                stream_options=dict(include_usage=True), max_tokens=limit, temperature=0)
    if key == "tool":
        body.update(tools=P["tools"], tool_choice="auto")
    body.update(settings(family, thinking, budget))
    return body


def sample(lines, task, limit, start, now=time.monotonic):
    first = visible = last = usage = finish = None
    content, calls = [], {}
    reason_chars = 0
    done = False
    for line in lines:
        if not line.startswith(b"data:"):
            continue
        chunk = line[5:].strip()
        if chunk == b"[DONE]":
            done = True
            break
        if not chunk:
            continue
        event = json.loads(chunk)
        if event.get("error"):
            raise ValueError("server sent an error event")
        usage = event.get("usage") or usage
        for choice in event.get("choices", []):
            if choice.get("index", 0) != 0:
                raise ValueError("more than one sequence")
            finish = choice.get("finish_reason") or finish
            d = choice.get("delta") or {}
            reason = d.get("reasoning_content") or d.get("reasoning") or ""
            text = d.get("content") or ""
            if text or reason or d.get("tool_calls"):
                last = now() - start
                if first is None:
                    first = last
                if visible is None and (text or d.get("tool_calls")):
                    visible = last
            content.append(text)
            reason_chars += len(reason)
            for part in d.get("tool_calls") or []:
                c = calls.setdefault(part.get("index", 0), {"name": "", "arguments": ""})
                for k in c:
                    c[k] += (part.get("function") or {}).get(k) or ""
    if not done or not usage or first is None or not finish:
        raise ValueError("stream incomplete or missing usage, content or finish reason")
    n = usage["completion_tokens"]
    if not isinstance(n, int) or not 1 <= n <= limit:
        raise ValueError("inconsistent completion count")
    result = "".join(content)
    rate = (n - 1) / (last - first) if n > 1 and last > first else None
    def rounded(x):
        return None if x is None else round(x, 5)
    row = dict(task=task, prompt=usage.get("prompt_tokens"),
               cache=(usage.get("prompt_tokens_details") or {}).get("cached_tokens"),
               tokens=n, limit=limit, first=rounded(first), visible=rounded(visible),
               last=rounded(last), seconds=rounded(now() - start), finish=finish,
               rate=rounded(rate), chars=len(result), reason_chars=reason_chars)
    key = task.removeprefix("think_")
    if key.startswith("spot_"):
        private = dict(output=result, calls=calls, done=True, finish=finish)
        row["valid"] = spotcheck.grade(key, private)["valid"]
    if key in P["test"] or key in ("warm", "ctx_620"):
        row["valid"] = test_reply(key, result, list(calls.values()), finish)
    return row


def test_reply(key, text, calls, finish):
    if finish == "length":
        return False
    value = text.strip()
    try:
        if key == "tool":
            return (len(calls) == 1 and calls[0]["name"] == "check_stock"
                    and json.loads(calls[0]["arguments"]) == {"sku": "AX-381", "warehouse": 7})
        if calls:
            return False
        if key == "warm":
            return value.strip(".").upper() == "OK"
        if key == "ctx_620":
            return value == f"{(417*787+761)%1000000:06d}"
        if key == "calc":
            return value.strip(".") == "44"
        if key == "schema":
            return json.loads(value.strip(chr(96)).removeprefix("json").strip()) == {"name": "Mira", "days": 29}
        if key == "caps":
            return value.replace(" ", "") == "F6,R2,R4,W5"
    except (ValueError, KeyError, TypeError):
        return False
    return False


def measure(port, task, body):
    # Loopback only. No prompts, completions or tool arguments go into the report.
    conn = http.client.HTTPConnection("127.0.0.1", port, timeout=1800)
    try:
        payload = json.dumps(body).encode()
        start = time.monotonic()
        conn.request("POST", "/v1/chat/completions", payload, {"Content-Type": "application/json"})
        response = conn.getresponse()
        if response.status != 200:
            raise RuntimeError(f"server returned HTTP {response.status}")
        return sample(response, task, body["max_tokens"], start)
    finally:
        conn.close()


def summary(rows):
    if not rows or any(r["tokens"] != 320 or r["limit"] != 320 or not r["rate"]
                       or not r["chars"] or r["reason_chars"] or r["visible"] is None
                       or r["finish"] != "length" for r in rows):
        raise ValueError("incomplete or reasoning stream in fixed-length speed set")
    return dict(count=len(rows), median=statistics.median(r["rate"] for r in rows),
                ttft=statistics.median(r["first"] for r in rows),
                pooled=sum(r["tokens"]-1 for r in rows) /
                       sum((r["tokens"]-1) / r["rate"] for r in rows))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--model", required=True, help="served model alias")
    parser.add_argument("--port", type=int, default=8080)
    parser.add_argument("--family", choices=["qwen", "glm", "muse", "minimax"], required=True)
    parser.add_argument("--suite", choices=["speed", "quality", "smoke", "budget", "q397", "q397-screen"], default="speed")
    parser.add_argument("--budget", type=int, help="MiniMax reasoning budget (speed uses 0, other suites default to 128)")
    parser.add_argument("--out", type=Path, required=True, help="new JSON Lines file")
    a = parser.parse_args()
    if a.budget is None:
        a.budget = 0 if a.suite == "speed" else 128
    if a.family == "minimax" and a.suite == "speed" and a.budget != 0:
        parser.error("Use --budget 0 for the visible-only speed comparison")
    if a.suite in ("q397", "q397-screen"):
        if a.family != "qwen":
            parser.error("--suite q397 needs --family qwen")
        tasks = q397_tasks(screen=a.suite == "q397-screen")
    elif a.suite == "budget":
        if a.family != "minimax" or a.budget < 0:
            parser.error("Budget comparisons require --family minimax and a nonnegative budget")
        tasks = ["calc", "tool", "schema"] + list(spotcheck.prompts())
    elif a.suite == "quality":
        keys = list(spotcheck.prompts())
        tasks = keys + ["think_" + k for k in keys]
    elif a.suite == "smoke":
        tasks = list(P["test"])
    elif a.family == "muse":
        tasks = FIXED[::-1]
    else:
        tasks = FIXED + FIXED[::-1]
    rows = []
    with a.out.open("x", encoding="utf-8") as out:
        for name in ["warm"] + tasks:
            row = measure(a.port, name, request(a.model, a.family, name, a.budget, q397=a.suite in ("q397", "q397-screen")))
            if a.family == "minimax":
                row["reasoning_budget"] = None if name.startswith("think_") else a.budget
            print(json.dumps(row), file=out, flush=True)
            print(name, row["tokens"], row["rate"], row.get("valid", ""), flush=True)
            if name != "warm":
                rows.append(row)
    if a.suite == "q397":
        print(json.dumps(summary(rows[:20]), indent=2))
        for label, group in (("controls", rows[20:27]), ("standard", rows[27:51]), ("thinking", rows[51:])):
            print(label, sum(r["valid"] for r in group), "/", len(group))
    elif a.suite in ("speed", "q397-screen"):
        print(json.dumps(summary(rows), indent=2))
    elif a.suite == "budget":
        for label, group in (("controls", rows[:3]), ("strict", rows[3:])):
            print(label, sum(r["valid"] for r in group), "/", len(group))
    else:
        for mode in ("standard", "thinking"):
            group = [r for r in rows if r["task"].startswith("think_") == (mode == "thinking")]
            if group:
                print(mode, sum(x["valid"] for x in group), "/", len(group))


if __name__ == "__main__":
    main()
