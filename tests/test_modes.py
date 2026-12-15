import json
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SLUG = "christmas"
MOVIE = "backgrounds/1-live-fireplace.mp4"


class Modes(unittest.TestCase):
    def setUp(self):
        sandbox = tempfile.TemporaryDirectory()
        self.addCleanup(sandbox.cleanup)
        self.home = Path(sandbox.name)
        state = self.home / ".local/state/omarchy"
        self.choice = state / "christmas-mode.json"
        self.theme = self.home / ".config/omarchy/themes" / SLUG
        self.background = state / "current/background"
        self.current = state / "current/theme.name"
        self.generation = state / "current/theme.generation"
        self.current.parent.mkdir(parents=True)
        self.current.write_text("nord")
        command = self.home / "omarchy"
        command.write_text("""#!/bin/sh
set -eu
if [ "$1 $2 $3" = "theme bg set" ]; then
    [ -f "$4" ]
    exec /usr/bin/ln -sfn "$4" "$HOME/.local/state/omarchy/current/background"
fi
[ "$1 $2" = "theme set" ]
[ "$3" != "missing" ]
cd "$HOME/.local/state/omarchy/current"
echo "$3" > theme.name
echo "$$" > theme.generation
""")
        command.chmod(0o700)

    def select(self, mode, success=True):
        result = subprocess.run(
            [sys.executable, ROOT / "control.py", mode],
            check=False,
            env=dict(os.environ, HOME=str(self.home), PATH=str(self.home)),
            capture_output=True,
            text=True,
            timeout=5,
        )
        self.assertEqual(result.returncode == 0, success, result.stderr)
        if success:
            self.assertEqual(json.loads(self.choice.read_text())["mode"], mode)

    def test_snow_leaves_themes_alone(self):
        self.select("snow")
        self.select("off")
        self.assertFalse(self.theme.exists())
        self.assertFalse(self.generation.exists())

    def test_repeat_selection_preserves_original_theme_and_user_edits(self):
        self.select("christmas")
        self.assertEqual(self.current.read_text().strip(), SLUG)
        self.assertEqual(self.background.resolve(), self.theme / MOVIE)
        self.assertEqual(
            (self.theme / MOVIE).stat().st_size, (ROOT / "theme" / MOVIE).stat().st_size
        )
        custom = self.theme / "backgrounds/live-fireplace.jpg"
        custom.write_bytes(b"custom wallpaper")
        self.select("christmas")
        self.select("snow")
        self.assertEqual(self.current.read_text().strip(), "nord")
        self.select("christmas")
        self.assertEqual(custom.read_bytes(), b"custom wallpaper")
        self.select("off")
        self.assertEqual(self.current.read_text().strip(), "nord")

    def test_existing_selection_and_later_manual_choice_take_priority(self):
        self.current.write_text(SLUG)
        self.select("christmas")
        self.select("off")
        self.assertEqual(self.current.read_text(), SLUG)
        self.current.write_text("nord")
        self.select("christmas")
        self.current.write_text("osaka")
        self.select("off")
        self.assertEqual(self.current.read_text(), "osaka")
        self.select("christmas")
        self.generation.write_text("manual-reselection")
        self.select("off")
        self.assertEqual(self.current.read_text().strip(), SLUG)

    def test_existing_christmas_keeps_its_still_and_recovers_it_on_exit(self):
        self.current.write_text(SLUG)
        still = self.theme / "backgrounds/live-fireplace.jpg"
        still.parent.mkdir(parents=True)
        still.write_bytes(b"existing still")
        self.background.symlink_to(still)
        palette = (ROOT / "theme/colors.toml").read_bytes()
        (self.theme / "colors.toml").write_bytes(palette)
        self.select("christmas")
        self.assertEqual(self.background.resolve(), self.theme / MOVIE)
        self.select("christmas")
        self.select("snow")
        self.assertEqual(self.background.resolve(), still)
        self.assertEqual(still.read_bytes(), b"existing still")
        self.assertEqual((self.theme / "colors.toml").read_bytes(), palette)
        self.assertFalse(self.generation.exists())

        self.select("christmas")
        other = self.home / "manual.jpg"
        other.touch()
        self.background.unlink()
        self.background.symlink_to(other)
        self.select("off")
        self.assertEqual(self.background.resolve(), other)

    def test_remembered_still_switches_to_the_video_in_the_picker(self):
        staged = self.current.parent / "theme" / MOVIE
        staged.parent.mkdir(parents=True)
        staged.touch()
        still = staged.with_name("live-fireplace.jpg")
        still.touch()
        self.background.symlink_to(still)
        self.select("christmas")
        self.assertEqual(self.background.resolve(), staged)

    def test_upgrade_preserves_the_original_restore_target(self):
        self.current.write_text("christmas-hearth")
        self.generation.write_text("v1")
        self.choice.write_text(
            json.dumps({"mode": "christmas", "restore": "nord", "generation": "v1"})
        )
        self.select("christmas")
        self.assertEqual(self.current.read_text().strip(), SLUG)
        self.select("off")
        self.assertEqual(self.current.read_text().strip(), "nord")

    def test_existing_theme_cannot_redirect_the_movie(self):
        self.theme.mkdir(parents=True)
        (self.theme / "colors.toml").write_bytes(
            (ROOT / "theme/colors.toml").read_bytes()
        )
        (self.theme / "backgrounds").symlink_to(self.home)
        self.select("christmas", success=False)
        self.assertFalse((self.home / Path(MOVIE).name).exists())
        self.assertFalse(self.generation.exists())

    def test_restore_handmade_theme_name(self):
        self.current.write_text("Walk Handmade Theme")
        self.select("christmas")
        self.select("off")
        self.assertEqual(self.current.read_text().strip(), "Walk Handmade Theme")

    def test_restore_failure_still_stops_snow(self):
        self.current.write_text("missing")
        self.select("christmas")
        self.select("off", success=False)
        self.assertEqual(json.loads(self.choice.read_text())["mode"], "off")

    def test_conflicting_theme_or_broken_link_keeps_previous_mode(self):
        self.select("snow")
        self.theme.parent.mkdir(parents=True)
        self.theme.symlink_to("missing")
        self.select("christmas", success=False)
        self.assertTrue(self.theme.is_symlink())
        self.theme.unlink()
        self.theme.mkdir()
        palette = self.theme / "colors.toml"
        palette.write_text("custom palette")
        self.select("christmas", success=False)
        self.assertEqual(palette.read_text(), "custom palette")
        self.assertEqual(json.loads(self.choice.read_text())["mode"], "snow")
        self.assertFalse(self.generation.exists())

    def test_corrupt_state_and_invalid_commands_cannot_select_a_theme(self):
        self.choice.write_text("{")
        self.select("snow")
        self.select("other", success=False)
        self.assertEqual(json.loads(self.choice.read_text())["mode"], "snow")
        self.assertFalse(self.generation.exists())
