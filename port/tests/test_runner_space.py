"""Check runner limits without allocating files or filling the disk."""

import os
import sys
import unittest
from pathlib import Path
from unittest.mock import Mock, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import check_runner_space


@patch.dict(os.environ, GITHUB_ACTIONS="true")
class RunnerSpaceTests(unittest.TestCase):
    @patch("check_x86.shutil.disk_usage")
    def test_growth_respects_reserve(self, usage):
        usage.return_value.free = (50 << 30) + (128 << 20)
        check_runner_space(128)
        usage.return_value.free -= 1
        with self.assertRaisesRegex(SystemExit, "50 GiB"):
            check_runner_space(128)

    def test_count_existing_files(self):
        root, program = Mock(), Mock()
        root.rglob.return_value = [program]
        program.stat.return_value.st_size = (5 << 30) - (8 << 20)
        with self.assertRaisesRegex(SystemExit, "5 GiB"):
            check_runner_space(8, root)

    @patch.dict(os.environ, GITHUB_ACTIONS="false")
    @patch("check_x86.shutil.disk_usage")
    def test_local_runs_use_local_storage_policy(self, usage):
        check_runner_space(128)
        usage.assert_not_called()
