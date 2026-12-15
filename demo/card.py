"""A little terminal Christmas card. Run in foot, 26 columns by 17 rows."""

import os
import signal
import sys

tree = [
    "       *       ",
    "               ",
    "      gGg      ",
    "     gGrGg     ",
    "    gYGgGGg    ",
    "     gGgGg     ",
    "    ggGrgYg    ",
    "   gRGgGGGgg   ",
    "  gGGgYgggGgg  ",
    "   gggGGGgRg   ",
    "  gGgRGgYGggg  ",
    " gYGGggGggGRGg ",
    "gggggGggggggggg",
    "      bbb      ",
]
colors = {"g": 2, "G": 10, "r": 1, "R": 9, "Y": 11, "b": 3}


def draw(*_):
    columns, rows = os.get_terminal_size()
    print("\033[?25l\033[2J", end="")

    def center(y, width):
        print(
            f"\033[{max(1, (rows - 10) // 2 + y)};{max(1, (columns - width) // 2 + 1)}H",
            end="",
        )

    for i in range(0, len(tree), 2):
        center(i // 2 + 1, 15)
        for a, b in zip(tree[i], tree[i + 1]):
            if a == "*":
                print("\033[93m✦\033[0m", end="")
            elif a == b == " ":
                print(" ", end="")
            elif a == " ":
                print(f"\033[38;5;{colors[b]}m▄\033[0m", end="")
            elif b == " ":
                print(f"\033[38;5;{colors[a]}m▀\033[0m", end="")
            else:
                print(f"\033[38;5;{colors[a]};48;5;{colors[b]}m▀\033[0m", end="")
    title = "Christmas Hearth" if "theme" in sys.argv else "Christmas Mode"
    center(9, len(title))
    print(f"\033[1m{title}\033[0m", end="")
    center(10, 11)
    print("\033[33mfor Omarchy\033[0m", end="", flush=True)


signal.signal(signal.SIGWINCH, draw)
draw()
sys.stdin.readline()
