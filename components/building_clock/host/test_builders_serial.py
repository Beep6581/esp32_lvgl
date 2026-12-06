"""Host-only checks for the hardware-log summarizer; no device is required."""

import unittest
from unittest.mock import patch

from summarize_builders_serial import summarize


class SerialSummaryTests(unittest.TestCase):
    def summary(self, text):
        with patch("pathlib.Path.read_text", return_value=text):
            return summarize("fixture.log")

    def test_metrics_and_sampled_intervals(self):
        result = self.summary("""
\x1b[0;32mI (1182) builders: seed=6a09e667f3bcc909 version=6 attempt=0 family=2\x1b[0m
I (1149) builders: profiling clock: 1984-10-26 14:37:35, system time ignored
I (6211) builders: full RGB565: submit=20.0 FPS unique=101 frames/5050ms render=28000/30000us capture+lock=200/42000us wait=3/9000us late=2
I (6213) builders: sim: steps=101 mean=1000us window-max=43000us worst-ever=43000us backlog=32/35ms late-passes=0 errors=0 | internal=93000 largest=47000 psram=6700000 stacks(sim/render)=4700/5800 B
I (6233) builders: site: ms=5000 clock=14:37:40 current=14:37 target=14:37 phases=0/0/0/0 routes-failed=0
I (26233) builders: site: ms=25000 clock=14:38:00 current=14:37 target=14:38 phases=0/0/0/1
I (51233) builders: site: ms=50000 clock=14:38:25 current=14:37 target=14:38 phases=0/0/0/7
I (56233) builders: site: ms=55000 clock=14:38:30 current=14:37 target=14:38 phases=0/0/0/8
I (61233) builders: site: ms=60000 clock=14:38:35 current=14:37 target=14:38 phases=0/0/0/9
I (66233) builders: site: ms=65000 clock=14:38:40 current=14:38 target=14:38 phases=0/0/0/0
""")
        self.assertEqual(result["family"], 2)
        self.assertEqual(result["render_windows"], 1)
        self.assertEqual(result["render_max_ms"], 30)
        self.assertEqual(result["late_frames"], 2)
        self.assertEqual(result["sim_step_max_ms"], 43)
        self.assertEqual(result["sim_window_mean_ms_range"], [1, 1])
        self.assertEqual(result["route_failures"], 0)
        self.assertEqual(result["minimum_free_stacks"], {"simulation": 4700, "render": 5800})
        self.assertEqual(result["first_project"]["recognizable_seconds_interval"], [25, 30])
        self.assertEqual(result["first_project"]["stable_seconds_interval"], [35, 40])

    def test_incomplete_project_is_not_reported_complete(self):
        result = self.summary("""
builders: profiling clock: 1984-10-26 23:59:35
site: ms=5000 clock=23:59:40 current=23:59 target=23:59 phases=0/0/0/0
site: ms=30000 clock=00:00:05 current=23:59 target=00:00 phases=5/5/5/5
site: ms=90000 clock=00:01:05 current=23:59 target=00:01 phases=7/7/7/2
""")
        self.assertIsNone(result["first_project"]["stable_seconds_interval"])
        self.assertIsNone(result["first_project"]["recognizable_seconds_interval"])

    def test_empty_and_crash_logs(self):
        self.assertEqual(self.summary("")["render_windows"], 0)
        self.assertEqual(len(self.summary("Guru Meditation Error: stack failure")["fatal_lines"]), 1)

    def test_incremental_pacing_and_skipped_duplicates(self):
        result = self.summary("""
builders: damage: commands-max=2029 tiles(mean/max)=12/94 copied-mean=2 fallbacks=0 unchanged=3
builders: pacing: intervals=151 us(min/mean/max)=28000/33000/45000 bins(<20/25/30/40/60/>=60ms)=0/0/1/149/1/0
builders: dirty RGB565: submit=30.2 FPS unique=151 frames/5000ms render=6500/18000us capture+lock=500/6000us wait=50/2000us late=1
""")
        self.assertEqual(result["fps_range"], [30.2, 30.2])
        self.assertEqual(result["commands_max"], 2029)
        self.assertEqual(result["full_redraw_fallbacks"], 0)
        self.assertEqual(result["unchanged_frames_skipped"], 3)
        self.assertEqual(result["submission_interval_max_ms"], 45)
        self.assertEqual(sum(result["submission_interval_bins"].values()), 151)


if __name__ == "__main__":
    unittest.main()
