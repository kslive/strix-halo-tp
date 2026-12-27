"""Unit checks for paired speed comparisons. All inputs are synthetic."""
from contextlib import redirect_stdout
from io import StringIO
import unittest

from paired import matched, telemetry


def run(mode, repeat, speed):
    prompts = list(range(10))
    return dict(mode=mode, round=repeat, speed=[
        dict(tokens=320, rate=speed, task=f"prompt_{i}") for i in prompts + prompts[::-1]
    ])


def results(*trials):
    report = StringIO()
    with redirect_stdout(report):
        matched(trials)
    return report.getvalue()


class PairedTest(unittest.TestCase):
    def test_matched_controls(self):
        actual = results(run(0, 1, 21), run(1, 1, 42), run(1, 2, 28), run(0, 2, 42))
        self.assertIn("20/20 requests, 10/10 prompt pairs", actual)
        self.assertIn("0/20 requests, 0/10 prompt pairs", actual)
        self.assertIn("leave one prompt out    +100.00% to +100.00%", actual)
        self.assertIn("28.00 to 33.60    +20.00% across 2 matched rounds", actual)
        self.assertIn("wins 10/10 prompts    leave one prompt out    +20.00% to +20.00%", actual)

    def test_single_dominant_prompt(self):
        trial = run(1, 1, 40)
        trial["speed"][0]["rate"] = trial["speed"][-1]["rate"] = 20
        actual = results(run(0, 1, 40), trial)
        self.assertIn("leave one prompt out    -10.00% to +0.00%", actual)

    def test_power_and_traffic(self):
        trial = run(1, 1, 40)
        for row in trial["speed"]:
            row["seconds"] = 8.0
        data = dict(seconds=160.0, unaccounted_s=.01, power_samples=640,
                    temperature_samples=320, max_gap_s=.5, mean_watts=100.0,
                    joules_per_token=2.5, min_available_gib=12, peak_gfx_c=80,
                    peak_tctl_c=85, median_gpu_mhz=2800, rdma_gib=40.0,
                    rx_lost_frames=0)
        trial["sensors"] = [dict(data), dict(data)]
        with redirect_stdout(StringIO()) as out:
            telemetry([trial])
        self.assertIn("5.000 J/token", out.getvalue())
        for field, altered in (("rdma_gib", 43), ("seconds", 170), ("power_samples", 100),
                               ("joules_per_token", 1.5), ("rx_lost_frames", -1)):
            trial["sensors"][0] = dict(data, **{field: altered})
            with self.assertRaises(ValueError):
                telemetry([trial])

    def test_unpaired(self):
        with self.assertRaisesRegex(ValueError, "missing matched control"):
            results(run(0, 1, 40), run(1, 2, 40))
        for key, value in [("tokens", 160), ("task", "different")]:
            trial = run(1, 1, 40)
            trial["speed"][0][key] = value
            with self.assertRaisesRegex(ValueError, "matching prompts"):
                results(run(0, 1, 40), trial)


if __name__ == "__main__":
    unittest.main()
