"""The integration tests' driftspec domain (DS-1190): driftspec's domains/driftspec and mappings/driftspec.json at the
commit driftspec.pin names, fetched once a session (tests/support/driftspec_domain.py)."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "support"))

from driftspec_domain import fetch  # noqa: E402


@pytest.fixture(scope="session")
def driftspec(tmp_path_factory) -> Path:
    """The root that holds domains/driftspec and mappings/driftspec.json."""
    return fetch(tmp_path_factory.mktemp("driftspec-domain"))
