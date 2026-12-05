import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "benchmarks"))
import generate_profile


def measurements():
    return {
        "benchmarks": [
            {
                "run_name": f"twain/profile/{type_name}/{method}",
                "aggregate_name": "median",
                "repetitions": 3,
                "real_time": index + 1,
                "time_unit": "ns",
            }
            for type_name in generate_profile.TYPES
            for index, method in enumerate(generate_profile.METHODS)
        ]
    }


class GenerateProfileTests(unittest.TestCase):
    def test_complete_profile_contains_type_specializations(self):
        data = measurements()
        data["benchmarks"][0]["time_unit"] = "us"
        result = generate_profile.generate(data)
        self.assertIn("benchmark_result<std::int8_t>{1.000000000e+03f", result)
        self.assertIn("benchmark_result<double>{", result)
        self.assertIn("#define TWAIN_BENCHMARK_RESULT", result)

    def test_missing_failed_and_duplicate_measurements_are_rejected(self):
        data = measurements()
        data["benchmarks"].pop()
        with self.assertRaisesRegex(ValueError, "missing benchmark medians"):
            generate_profile.generate(data)

        data = measurements()
        data["benchmarks"][0]["error_occurred"] = True
        with self.assertRaisesRegex(ValueError, "benchmark failed"):
            generate_profile.generate(data)

        data = measurements()
        data["benchmarks"].append(data["benchmarks"][0])
        with self.assertRaisesRegex(ValueError, "duplicate median"):
            generate_profile.generate(data)


if __name__ == "__main__":
    unittest.main()
