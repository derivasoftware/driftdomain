"""The driftspec domain for driftdomain's Python tests (DS-1190), as cmake/driftspec_domain.cmake gives it to the C++
ones: domains/driftspec and mappings/driftspec.json live in driftspec, read at the commit driftspec.pin names.

DD_DRIFTSPEC_SOURCE, when set, is a driftspec checkout used as it is. Otherwise the two paths are fetched at the pin
into a folder of the test session: one commit, without the blobs of any other path, from FLEET_GIT's driftspec (the
fleet's CI) or from deriva's GitLab. A fetch that fails fails the tests that need it, saying why: never a skip.
"""
from __future__ import annotations

import os
import re
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PUBLIC = "https://gitlab.semantiqa.dev/deriva/drift"


def pin() -> str:
    """The driftspec commit driftspec.pin names, a full sha."""
    sha = (ROOT / "driftspec.pin").read_text(encoding="utf-8").strip()
    if not re.fullmatch(r"[0-9a-f]{40}", sha):
        raise RuntimeError(f"driftspec.pin names no full driftspec commit (40 hex): {sha!r}")
    return sha


def fetch(into: Path) -> Path:
    """The root holding domains/driftspec and mappings/driftspec.json: DD_DRIFTSPEC_SOURCE, or the pin fetched into
    `into`."""
    source = os.environ.get("DD_DRIFTSPEC_SOURCE")
    if source:
        root = Path(source)
    else:
        root, sha = into / "driftspec", pin()
        root.mkdir(parents=True, exist_ok=True)
        git = os.environ.get("FLEET_GIT") or PUBLIC
        for step in (["init", "-q"], ["remote", "add", "origin", f"{git}/driftspec.git"],
                     ["fetch", "-q", "--depth", "1", "--filter=blob:none", "origin", sha],
                     ["sparse-checkout", "set", "--no-cone", "/domains/driftspec/", "/mappings/driftspec.json"],
                     ["checkout", "-q", "FETCH_HEAD"],
                     # the checkout took the blobs from the remote; now it names deriva's GitLab, never a token
                     ["remote", "set-url", "origin", f"{PUBLIC}/driftspec.git"]):
            done = subprocess.run(["git", "-C", str(root), *step], capture_output=True, encoding="utf-8")
            if done.returncode:
                said = re.sub(r"//[^@/]*@", "//", f"{' '.join(step)}: {done.stderr}")  # never a token in the log
                raise RuntimeError(f"driftspec domain at {sha} (driftspec.pin): git {said}")
    for needed in ("domains/driftspec", "mappings/driftspec.json"):
        if not (root / needed).exists():
            raise RuntimeError(f"driftspec domain: {root} holds no {needed}")
    return root
