"""Network-free tests for the timestamp and answer filters."""
import json
import unittest
import stream
from report import report


def event(delta=None, finish=None, **extra):
    d = dict(choices=[dict(index=0, delta=delta or {}, finish_reason=finish)], **extra)
    return b"data: " + json.dumps(d).encode() + b"\n"


def read(deltas, task="py_cache", tokens=320, finish="length", complete=True):
    prefix = [b"\n", b":ping\n", event({"role": "assistant"})]
    lines = prefix + [event(x) for x in deltas] + [
        event(finish=finish, usage=dict(prompt_tokens=21, completion_tokens=tokens))]
    if complete:
        lines.append(b"data: [DONE]\n")
    ticks = iter(range(1, 200))
    return stream.sample(lines, task, 320, 0, lambda: next(ticks))


class StreamTest(unittest.TestCase):
    def test_397_sequence(self):
        self.assertEqual(stream.q397_tasks(screen=True), stream.q397_tasks()[:10])
        names = ["warm"] + stream.q397_tasks()
        self.assertEqual(len(names), 76)
        self.assertEqual(names[1:21], stream.FIXED + stream.FIXED[::-1])
        self.assertEqual(names[21:28], ["tool", "calc", "schema", "caps", "think_calc", "ctx_620", "ctx_620"])
        requests = [stream.request("q", "qwen", k, q397=True) for k in names]
        limits = [26] + [320]*20 + [210, 160, 128, 128, 1024, 320, 320] + [112]*24 + [1024]*24
        self.assertEqual([x["max_tokens"] for x in requests], limits)
        for name, body in zip(names, requests):
            self.assertEqual(body["chat_template_kwargs"]["enable_thinking"], name.startswith("think_"))
        self.assertEqual(requests[26], requests[27])
        value = f"{(417*787+761)%1000000:06d}"
        self.assertIn(f"00417 value {value}\n", requests[26]["messages"][0]["content"])
        for text, ok in [(value, True), (value+".", False), ("", False)]:
            row = read([{"content": text or "x"}], "ctx_620", tokens=1, finish="stop")
            self.assertIs(row["valid"], ok)
        with self.assertRaises(ValueError):
            stream.request("q", "minimax", "py_cache", q397=True)

    def test_minimax_budgets(self):
        for budget in (0, 128):
            for name, limit in [("warm", 128), ("tool", 768), ("calc", 1024),
                                ("spot_01", 1024), ("py_cache", 320)]:
                body = stream.request("test", "minimax", name, budget)
                self.assertEqual(body["reasoning_budget_tokens"], budget)
                self.assertEqual(body["max_tokens"], limit)
                self.assertEqual(body["reasoning_effort"], "low")
        self.assertNotIn("reasoning_budget_tokens", stream.request("test", "minimax", "think_spot_01"))

    def test_usage_and_interval(self):
        r = read([{"content": "first"}, {"content": "middle"}, {"content": "last"}])
        self.assertEqual((r["first"], r["last"], r["seconds"]), (1, 3, 4))
        self.assertEqual(r["rate"], 319/2)
        self.assertEqual(stream.summary([r])["median"], r["rate"])
        self.assertNotIn("middle", json.dumps(r))

    def test_reasoning_is_separate(self):
        r = read([{"reasoning_content": "abc"}, {"content": "def"}])
        self.assertEqual((r["first"], r["visible"], r["chars"], r["reason_chars"]), (1, 2, 3, 3))
        with self.assertRaises(ValueError):
            stream.summary([r])

    def test_coalesced_and_hidden(self):
        for d in [[{"content": "x"}], [{"reasoning": "x"}, {"reasoning": "y"}]]:
            r = read(d)
            with self.assertRaises(ValueError):
                stream.summary([r])

    def test_short(self):
        r = read([{"content": "4"}, {"content": "4"}], "calc", 2, "stop")
        self.assertTrue(r["valid"])
        with self.assertRaises(ValueError):
            stream.summary([r])

    def test_missing_done(self):
        with self.assertRaises(ValueError):
            read([{"content": "out"}], complete=False)

    def test_tool_split(self):
        parts = [dict(tool_calls=[dict(index=0, function=f)]) for f in [
            dict(name="check_stock", arguments='{"sku":"AX-381",'),
            dict(arguments='"warehouse":7}')]]
        r = read(parts, "tool", 15, "tool_calls")
        self.assertTrue(r["valid"])
        self.assertNotIn("AX-381", json.dumps(r))

    def test_answers(self):
        r = read([{"content": "60"}], "spot_01", 2, "stop")
        self.assertTrue(r["valid"])
        self.assertFalse(read([{"content": "60"}], "spot_01", 2)["valid"])

    def test_profiles(self):
        for family in ["glm", "qwen", "muse"]:
            b = stream.request("test", family, "think_spot_01")
            self.assertEqual(b["max_tokens"], 1024)
            self.assertNotIn("reasoning_budget_tokens", b)
            self.assertTrue(b["chat_template_kwargs"]["enable_thinking"])
        self.assertEqual(stream.request("test", "glm", "warm")["reasoning_budget_tokens"], 0)

    def test_published_results(self):
        self.assertGreaterEqual(len(report(check=True)), 8)


if __name__ == "__main__":
    unittest.main()
