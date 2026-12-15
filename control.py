"""Remember which theme we replaced, even across a shell reload."""

import fcntl
import json
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent
SLUG = "christmas-hearth"
THEME = Path.home() / ".config/omarchy/themes" / SLUG
STATE = Path.home() / ".local/state/omarchy"
CHOICE = STATE / "christmas-mode.json"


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
    # Never replace an existing theme or import executable configuration.
    source = ROOT / "theme"
    if THEME.exists() or THEME.is_symlink():
        palette = THEME / "colors.toml"
        if (
            THEME.is_symlink()
            or not palette.is_file()
            or palette.read_text().partition("\n")[0]
            != "# Christmas Hearth, io.github.parkerrdev.christmas"
        ):
            raise ValueError(f"Different theme already installed at {THEME}")
        return
    THEME.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=THEME.parent) as staging:
        target = Path(staging) / SLUG
        target.mkdir()
        for file in source.rglob("*"):
            if not file.is_file():
                continue
            relative = file.relative_to(source)
            if relative.parts[0] == "backgrounds" and file.suffix in (".jpg", ".mp4"):
                (target / relative.parent).mkdir(parents=True, exist_ok=True)
            elif str(relative) not in (
                "colors.toml",
                "CREDITS.md",
                "LICENSE",
                "preview.png",
            ):
                continue
            shutil.copyfile(file, target / relative)
        target.rename(THEME)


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
    # Choosing another theme and then coming back is a new user decision.
    owns = current == SLUG and previous.get("generation") == theme_field("generation")
    choice = {"mode": mode}
    if mode == "christmas":
        if current != SLUG:
            if not current:
                raise ValueError("Select an Omarchy theme first")
            install_theme()
            set_theme(SLUG)
            choice.update(restore=current, generation=theme_field("generation"))
        elif owns:
            choice.update(
                restore=previous.get("restore"), generation=previous["generation"]
            )
    elif owns and previous.get("restore"):
        # A deleted theme must not make it impossible to stop snow.
        save(choice)
        set_theme(previous["restore"])
        return
    save(choice)


if __name__ == "__main__":
    STATE.mkdir(parents=True, exist_ok=True)
    with (STATE / "christmas-mode.lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        choose(sys.argv[1])
