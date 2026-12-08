import unittest

from compare_builders_replay import compare


class ReplayComparison(unittest.TestCase):
    initial = "Replay: world=12345678 initial=abcdef01\n"
    first = "Replay: ms=5000 state=87654321\n"

    def test_exact_and_repeated_sample(self):
        result = compare(self.initial.lower() + self.first * 2, self.initial + self.first)
        self.assertTrue(result["passed"])
        self.assertEqual(result["checkpoints_compared"], 1)

    def test_changed_state(self):
        self.assertFalse(compare(self.initial + self.first, self.initial + self.first.replace("87654321", "00000000"))["passed"])

    def test_missing_host_sample(self):
        self.assertFalse(compare(self.initial + self.first, self.initial)["passed"])

    def test_missing_or_multiple_boots(self):
        for log in (self.first, self.initial * 2):
            with self.assertRaises(ValueError):
                compare(log, self.initial + self.first)

    def test_changed_world(self):
        self.assertFalse(compare(self.initial + self.first, self.initial.replace("12345678", "00000000") + self.first)["passed"])


if __name__ == "__main__":
    unittest.main()
