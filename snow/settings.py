"""Return a bounded settings document from a regular file, or use defaults."""

import os
import stat
import sys
from pathlib import Path

LIMIT = 16 * 1024


def read(path):
    try:
        fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK | os.O_NOCTTY)
        try:
            info = os.fstat(fd)
            if not stat.S_ISREG(info.st_mode) or info.st_size > LIMIT:
                return b""
            data = os.read(fd, LIMIT + 1)
            return data if len(data) <= LIMIT else b""
        finally:
            os.close(fd)
    except OSError:
        return b""


if __name__ == "__main__":
    sys.stdout.buffer.write(read(Path.home() / ".config/omarchy-christmas/settings.json"))
