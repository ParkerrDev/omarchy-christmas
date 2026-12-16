"""Remember which theme we replaced, even across a shell reload."""

import fcntl
import json
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent
SLUG = "christmas"
SOURCE = ROOT / "theme"
MOVIE = Path("backgrounds/1-live-fireplace.mp4")
THEME = Path.home() / ".config/omarchy/themes" / SLUG
STATE = Path.home() / ".local/state/omarchy"
CHOICE = STATE / "christmas-mode.json"
BACKGROUND = STATE / "current/background"
LIVE = THEME / MOVIE
STAGED = STATE / "current/theme" / MOVIE


def theme_field(key):
    path = STATE / "current" / ("theme." + key)
    return path.read_text().strip() if path.is_file() else ""


def read_choice():
    try:
        data = json.loads(CHOICE.read_text())
    except (FileNotFoundError, ValueError):
        return {}
    return data if isinstance(data, dict) else {}


def save(choice):
    with tempfile.NamedTemporaryFile(dir=STATE, mode="w", delete=False) as f:
        json.dump(choice, f)
    Path(f.name).replace(CHOICE)


def install_theme():
    palette = THEME / "colors.toml"
    backgrounds = THEME / "backgrounds"
    if THEME.exists() or THEME.is_symlink():
        if (
            THEME.is_symlink()
            or backgrounds.is_symlink()
            or palette.is_symlink()
            or not palette.is_file()
            or not (
                (THEME / ".christmas-mode").is_file()
                or palette.read_bytes() == (SOURCE / "colors.toml").read_bytes()
            )
        ):
            raise ValueError(f"Different theme already installed at {THEME}")
        if LIVE.is_symlink():
            raise ValueError(f"Unexpected link at {LIVE}")
        if not LIVE.is_file():
            backgrounds.mkdir(exist_ok=True)
            with tempfile.TemporaryDirectory(dir=backgrounds) as staging:
                movie = Path(staging) / MOVIE.name
                shutil.copyfile(SOURCE / MOVIE, movie)
                LIVE.hardlink_to(movie)
        return

    THEME.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=THEME.parent) as staging:
        target = Path(staging) / SLUG
        (target / "backgrounds").mkdir(parents=True)
        for file in (
            "colors.toml",
            "CREDITS.md",
            "LICENSE",
            MOVIE,
            "backgrounds/live-fireplace.jpg",
        ):
            shutil.copyfile(SOURCE / file, target / file)
        (target / ".christmas-mode").touch()
        target.rename(THEME)


def set_background(path):
    subprocess.run(
        ["omarchy", "theme", "bg", "set", path],
        check=True,
        stdout=sys.stderr,
        timeout=15,
    )


def set_theme(name):
    if (
        not isinstance(name, str)
        or not name
        or name.startswith((".", "-"))
        or any(c in name for c in "/\x00\r\n")
    ):
        raise ValueError("Invalid theme name")
    subprocess.run(
        ["omarchy", "theme", "set", name], check=True, stdout=sys.stderr, timeout=60
    )
    if theme_field("name") != name:
        raise RuntimeError("The theme switch did not finish")


def choose(mode):
    if mode not in ("off", "snow", "christmas"):
        raise ValueError("Expected off, snow or christmas")
    previous = read_choice()
    current = theme_field("name")
    owns = (
        current in (SLUG, "christmas-hearth")
        and previous.get("mode") == "christmas"
        and previous.get("generation") == theme_field("generation")
    )
    choice = {"mode": mode}
    wallpaper = None
    if mode == "christmas":
        if not current:
            raise ValueError("Select an Omarchy theme first")
        install_theme()
        if owns:
            choice.update(previous)
        if current != SLUG:
            set_theme(SLUG)
            choice["restore"] = previous.get("restore") if owns else current
        choice["generation"] = theme_field("generation")
        background = BACKGROUND.resolve()
        if background not in (STAGED, LIVE):
            if current == SLUG and not choice.get("restore") and background.is_file():
                choice["background"] = str(background)
            # The background picker cycles staged paths. An already active
            # theme only gets its new video staged on the next theme switch.
            wallpaper = STAGED if STAGED.is_file() else LIVE
    elif owns and previous.get("restore"):
        # Save first so a deleted theme cannot prevent switching off the snow.
        save(choice)
        set_theme(previous["restore"])
        return
    elif owns and previous.get("background") and BACKGROUND.resolve() in (STAGED, LIVE):
        path = Path(previous["background"])
        if path.is_file():
            wallpaper = path

    save(choice)
    if wallpaper:
        set_background(wallpaper)


if __name__ == "__main__":
    STATE.mkdir(parents=True, exist_ok=True)
    with (STATE / "christmas-mode.lock").open("a") as lock:
        for attempt in range(21):
            try:
                fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
                break
            except BlockingIOError:
                if attempt == 20:
                    sys.exit("Another Christmas Mode change is still running")
                time.sleep(0.1)
        choose(sys.argv[1])
