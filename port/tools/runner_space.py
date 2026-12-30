"""Storage limits for the hosted replay and network heap benchmark."""

import os
import shutil
import sys
import tempfile
from contextlib import contextmanager
from pathlib import Path


STAGED = Path(__file__).resolve().parents[2] / "build/allocator-reference"


def check_runner_space(growth_mib, directory=None):
    if os.environ.get("GITHUB_ACTIONS") != "true":
        return
    # The sparse checkout remains on the runner until GitHub discards the job.
    roots = [STAGED] if directory is None else [STAGED, directory]
    used = sum(p.stat().st_size for root in roots for p in root.rglob("*") if p.is_file())
    growth = growth_mib << 20
    volumes = {Path.home(), Path.cwd(), Path(tempfile.gettempdir())}
    if sys.platform == "win32":
        volumes.add(Path(os.environ["SystemRoot"]).anchor)
    free = min(shutil.disk_usage(path).free for path in volumes)
    print(f"Benchmark files {used / 2**20:.1f} MiB, growth {growth_mib} MiB, least free {free / 2**30:.2f} GiB")
    if used + growth >= (5 << 30):
        raise SystemExit("Benchmark output would reach 5 GiB")
    if free - growth < (50 << 30):
        raise SystemExit("Benchmark requires 50 GiB free after estimated growth")


@contextmanager
def runner_case(growth_mib):
    check_runner_space(growth_mib)
    try:
        yield
    finally:
        check_runner_space(0)


if __name__ == "__main__":
    check_runner_space(int(sys.argv[1]))
