"""A program a test makes to stand for a command (DS-1370)."""
import stat
import sys
from pathlib import Path


def program(path: Path, code: str) -> str:
    """A command at `path` that runs `code` in Python: a script, and on Windows, which runs none, a .bat that starts it."""
    path.write_text(f"#!{sys.executable}\n{code}", encoding="utf-8")
    if sys.platform == "win32":
        start = path.with_suffix(".bat")
        start.write_text(f'@"{sys.executable}" "{path}" %*\n', encoding="utf-8")
        return str(start)
    path.chmod(path.stat().st_mode | stat.S_IEXEC)
    return str(path)
