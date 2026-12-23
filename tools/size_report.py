#!/usr/bin/env python3
"""Report how much of the application partition a firmware image uses.

Usage: python3 tools/size_report.py app.bin [previous-app.bin]
Exits with 1 when the image does not fit.
"""
import sys
from pathlib import Path

APP_PARTITION = 0x300000  # app0/app1 in app3M_fat9M_16MB
WARN_PERCENT = 95


def report(size, previous=None):
    """Return (text, fits) for an image of `size` bytes."""
    percent = size * 100 / APP_PARTITION
    text = f"app {size} B, {percent:.1f}% of {APP_PARTITION} B, {APP_PARTITION - size} B free"
    if previous is not None:
        text += f", {size - previous:+d} B vs previous"
    if size > APP_PARTITION:
        return "ERROR: " + text, False
    if percent >= WARN_PERCENT:
        return "WARNING: " + text, True
    return text, True


if __name__ == "__main__":
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    sizes = [Path(name).stat().st_size for name in sys.argv[1:]]
    message, ok = report(*sizes)
    print(message)
    sys.exit(0 if ok else 1)
