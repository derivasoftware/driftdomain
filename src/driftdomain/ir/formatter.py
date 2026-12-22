"""The generated C++ in the style of the code it joins."""
from __future__ import annotations

import subprocess
from pathlib import Path


class Formatter:
    """clang-format over each generated file's text, with a style file; without a clang-format, the text as written
    (a build-time library nobody reads). A checked-in file is generated with one: it is held to the style of its repo."""

    def __init__(self, binary: str | None, style_file: Path | None):
        self.binary = binary
        self.style_file = style_file

    def format(self, text: str, name: str) -> str:
        """The text formatted as a file called `name` (its extension says the language); a C++ file only."""
        if not self.binary or not name.endswith((".cpp", ".hpp", ".h", ".cc")):
            return text
        args = [self.binary, f"--assume-filename={name}"]
        if self.style_file:
            args.append(f"--style=file:{self.style_file}")
        done = subprocess.run(args, input=text, capture_output=True, encoding="utf-8", check=False)
        if done.returncode != 0:
            raise RuntimeError(f"clang-format refused {name}: {done.stderr.strip()}")
        return done.stdout
