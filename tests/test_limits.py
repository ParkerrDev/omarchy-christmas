import fcntl
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class Limits(unittest.TestCase):
    def test_settings(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / ".config/omarchy-christmas/settings.json"
            path.parent.mkdir(parents=True)
            def read():
                return subprocess.check_output(
                    [sys.executable, "-IB", ROOT / "snow/settings.py"],
                    env={"HOME":tmp}, timeout=2)
            self.assertEqual(read(), b"")
            path.write_bytes(b" " * 16384)
            self.assertEqual(len(read()), 16384)
            path.write_bytes(b" " * 16385)
            self.assertEqual(read(), b"")
            path.unlink()
            os.mkfifo(path)
            self.assertEqual(read(), b"")
            path.unlink()
            path.symlink_to(__file__)
            self.assertEqual(read(), b"")

    def test_mode_contention(self):
        with tempfile.TemporaryDirectory() as tmp:
            state = Path(tmp) / ".local/state/omarchy"
            state.mkdir(parents=True)
            with (state / "christmas-mode.lock").open("a") as lock:
                fcntl.flock(lock, fcntl.LOCK_EX)
                result = subprocess.run([sys.executable, ROOT / "control.py", "snow"],
                                        env={"HOME":tmp}, capture_output=True, timeout=4)
                self.assertIn(b"still running", result.stderr)
                self.assertFalse((state / "christmas-mode.json").exists())
