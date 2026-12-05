import argparse
import json
import math
import sys
from pathlib import Path


TYPES = {
    "int8": "std::int8_t",
    "uint8": "std::uint8_t",
    "int16": "std::int16_t",
    "uint16": "std::uint16_t",
    "int32": "std::int32_t",
    "uint32": "std::uint32_t",
    "int64": "std::int64_t",
    "uint64": "std::uint64_t",
    "float": "float",
    "double": "double",
}
METHODS = ("msb", "single_bit", "multi_bits", "bitwise", "logical")
NANOSECONDS = {"ns": 1.0, "us": 1e3, "ms": 1e6, "s": 1e9}


def generate(data):
    if not isinstance(data, dict) or not isinstance(data.get("benchmarks"), list):
        raise ValueError("input must contain a benchmark results array")
    results = {}
    for row in data["benchmarks"]:
        if not isinstance(row, dict):
            raise ValueError("invalid benchmark result")
        name = row.get("run_name", row.get("name", ""))
        if not name.startswith("twain/profile/"):
            continue
        if row.get("error_occurred"):
            raise ValueError(f"{name}: {row.get('error_message', 'benchmark failed')}")
        if row.get("aggregate_name") != "median":
            continue
        parts = name.split("/")
        if len(parts) != 4 or parts[2] not in TYPES or parts[3] not in METHODS:
            raise ValueError(f"unrecognized profile benchmark: {name}")
        if row.get("repetitions", 0) < 3:
            raise ValueError(f"{name}: at least three repetitions are required")
        try:
            value = float(row["real_time"]) * NANOSECONDS[row["time_unit"]]
        except (KeyError, TypeError, ValueError) as error:
            raise ValueError(f"{name}: invalid timing or unit") from error
        if not math.isfinite(value) or not 1e-37 <= value <= 3e38:
            raise ValueError(f"{name}: timing cannot be represented as a positive float")
        key = (parts[2], parts[3])
        if key in results:
            raise ValueError(f"{name}: duplicate median")
        results[key] = value

    missing = [(t, method) for t in TYPES for method in METHODS if (t, method) not in results]
    if missing:
        raise ValueError("missing benchmark medians: " + ", ".join(f"{t}/{m}" for t, m in missing))

    lines = [
        "#pragma once",
        "",
        "#ifdef TWAIN_HEADER_INCLUDED",
        '#error "Include the Twain benchmark profile before twain.hpp"',
        "#endif",
        "#ifdef TWAIN_BENCHMARK_RESULT",
        '#error "Only one Twain benchmark profile may be included"',
        "#endif",
        "#define TWAIN_BENCHMARK_RESULT",
        "",
        "#include <cstdint>",
        "",
        "namespace jrmwng::twain",
        "{",
        "    struct benchmark_result_data",
        "    {",
        "        float msb_duration;",
        "        float single_bit_duration;",
        "        float multi_bits_duration;",
        "        float bitwise_duration;",
        "        float logical_duration;",
        "    };",
        "",
        "    template <typename T>",
        "    inline constexpr benchmark_result_data benchmark_result{0.f, 1.f, 2.f, 3.f, 4.f};",
        "",
    ]
    for name, cpp_type in TYPES.items():
        values = ", ".join(f"{results[name, method]:.9e}f" for method in METHODS)
        lines += [
            "    template <>",
            f"    inline constexpr benchmark_result_data benchmark_result<{cpp_type}>{{{values}}};",
        ]
    lines += ["}", ""]
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description="Generate an opt-in Twain benchmark profile header.")
    parser.add_argument("input", type=Path, help="Google Benchmark JSON output")
    parser.add_argument("output", type=Path, help="generated C++ header")
    args = parser.parse_args()
    try:
        data = json.loads(args.input.read_text(encoding="utf-8"))
        result = generate(data)
        args.output.write_text(result, encoding="utf-8")
    except (OSError, ValueError, KeyError, TypeError) as error:
        print(f"error: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
