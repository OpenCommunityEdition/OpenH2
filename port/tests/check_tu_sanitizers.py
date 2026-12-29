"""Repeat the isolated TU input checks with native x86 instrumentation."""

import os
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe


def main():
    tests = Path(__file__).resolve().parent
    # The ranking replay has a separate reference contract. It remains in
    # the ordinary test run, outside the input checks exercised here.
    probes = sorted(p.stem for p in tests.glob("test_tu_*.py") if p.stem != "test_tu_matchmaking")
    if not probes:
        raise SystemExit("Missing TU input checks")
    checks = "UBSan" if sys.platform == "win32" else "ASan and UBSan"
    print(f"Running {len(probes)} x86 TU test modules with {checks}", flush=True)
    os.environ["OPENH2_TEST_SANITIZERS"] = "1"
    run_probe("""
#if !__has_feature(undefined_behavior_sanitizer) || defined(NDEBUG)
#error Expected UBSan and test assertions
#endif
#if defined(__linux__) && !__has_feature(address_sanitizer)
#error Expected Linux ASan
#endif
#include <cassert>
#include "tu_probe_assert.h"
int main()
{
	bool evaluated = false;
	match_assert(__FILE__, __LINE__, evaluated = true);
	assert(!evaluated);
}
""")
    for probe in probes:
        result = subprocess.run([sys.executable, "-m", "unittest", probe], cwd=tests,
                                capture_output="CI" in os.environ)
        if result.returncode:
            raise SystemExit(f"Instrumented {probe} failed. Repeat locally for diagnostics.")
    print(f"Sanitized {len(probes)} isolated TU test modules on {sys.platform}")


if __name__ == "__main__":
    main()
