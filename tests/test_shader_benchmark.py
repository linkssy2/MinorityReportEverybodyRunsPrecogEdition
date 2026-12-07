"""Summary validation only; no compiler timing or game launch."""
import importlib.util
from pathlib import Path
import unittest
from unittest.mock import patch
from subprocess import CompletedProcess

spec = importlib.util.spec_from_file_location("shader_benchmark", Path(__file__).resolve().parents[1] / "tools/benchmark_shader_compile.py")
benchmark = importlib.util.module_from_spec(spec)
spec.loader.exec_module(benchmark)


class ShaderBenchmarkTests(unittest.TestCase):
    def test_process_guard_refuses_running_game_or_query_failure(self):
        for status in (1, 2):
            with patch('sys.argv', ['benchmark', 'unused']), patch.object(
                    benchmark.subprocess, 'run', return_value=CompletedProcess([], status)) as run:
                with self.assertRaisesRegex(SystemExit, 'Stop the current game session'):
                    benchmark.main()
                self.assertEqual(run.call_count, 1)

    def rows(self):
        return [{"round": str(round_), "variant": name, "flags1": str(flag), "flags2": "0",
                 "elapsed_ns": str(ns), "compile_hresult": "0", "reflect_hresult": "0",
                 "blob_bytes": "492", "instructions": "2", "temp_registers": "1"}
                for name, flag in benchmark.FLAGS.items()
                for round_, ns in enumerate([1000000, 3000000, 2000000])]

    def test_median_ranges_and_reflection_failure(self):
        rows = self.rows()
        result = benchmark.summarize(rows, 3)
        for group in result.values():
            self.assertEqual((group["min_ms"], group["median_ms"], group["max_ms"]), (1, 2, 3))
            self.assertEqual(group["instruction_counts"], [2])
            self.assertEqual(group["blob_bytes"], [492])
            self.assertTrue(group["valid"])
        rows[0]["reflect_hresult"] = "-1"
        self.assertFalse(benchmark.summarize(rows, 3)["level1"]["valid"])

    def test_incomplete_duplicate_and_wrong_flags_rejected(self):
        with self.assertRaises(ValueError):
            benchmark.summarize(self.rows()[:-1], 3)
        rows = self.rows()
        rows[0]["round"] = "1"
        with self.assertRaises(ValueError):
            benchmark.summarize(rows, 3)
        rows = self.rows()
        rows[0]["flags1"] = "4"
        with self.assertRaises(ValueError):
            benchmark.summarize(rows, 3)


if __name__ == "__main__":
    unittest.main()
