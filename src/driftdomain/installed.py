"""driftdomain's own files, as its wheel installs them or as a checkout holds them (DS-979)."""
from __future__ import annotations

import json
import os
import sys
from pathlib import Path


class Installed:
    """Where the dd command, the domains, the mappings and the style file are, and which driftdomain this is. The
    wheel puts them in the package (bin/dd, domains/, mappings/, runtime/include, clang-format) with BUILD_INFO: its version, then the
    git sha it was built from. A checkout has them at its root and its version in version.json."""

    def __init__(self, package: Path | None = None):
        self.package: Path = package or Path(__file__).resolve().parent
        self.root: Path = self.package if self.wheel() else self.package.parents[1]

    def wheel(self) -> bool:
        """Installed from the wheel: the package carries its BUILD_INFO."""
        return (self.package / "BUILD_INFO").exists()

    def dd(self) -> Path:
        """The dd command the wheel ships; a checkout builds its own (build/dd)."""
        return self.package / "bin" / "dd" if self.wheel() else self.root / "build" / "dd"

    def domains(self) -> Path:
        """The folder of the domains' .dd files this driftdomain was built with."""
        return self.root / "domains"

    def mappings(self) -> Path:
        """The folder of the mappings onto a tool's model (driftspec.json)."""
        return self.root / "mappings"

    def runtime_include(self) -> Path:
        """The include folder a generated store compiles with: drift/dd/store and, in the wheel, nlohmann/json.hpp."""
        return self.root / "runtime" / "include"

    def style_file(self) -> Path:
        """driftdomain's clang-format style."""
        return self.root / ("clang-format" if self.wheel() else ".clang-format")

    def version(self) -> str:
        """driftdomain's version: BUILD_INFO's first line, or a checkout's version.json; unknown without either."""
        if self.wheel():
            return self._info()[0]
        manifest = self.root / "version.json"
        return json.loads(manifest.read_text(encoding="utf-8"))["version"] if manifest.exists() else "unknown"

    def revision(self) -> str | None:
        """The git sha the wheel was built from, BUILD_INFO's second line; None in a checkout."""
        return self._info()[1] if self.wheel() else None

    def _info(self) -> list[str]:
        return (self.package / "BUILD_INFO").read_text(encoding="utf-8").split()

    @staticmethod
    def run(argv: list[str] | None = None) -> int:
        """The `driftdomain` script the wheel installs: the shipped dd command, with the arguments given."""
        dd = Installed().dd()
        args = sys.argv[1:] if argv is None else argv
        os.execv(dd, [str(dd), *args])
        return 0  # not reached: execv replaces the process
