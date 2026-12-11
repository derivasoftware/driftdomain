"""The ds generator against the driftspec domain whole (DS-1063): every code the domain checks generates, in each module
whose kinds its checks are over, and none is refused: 15 of 15, the measure state-0.1.48 took by hand made a test. The
domain is read by dd (the wheel's or a checkout's build/dd); skips saying why when there is none."""
import json
import subprocess

import pytest

from driftdomain.ir.dschecks import DsChecks
from driftdomain.ir.dsdomain import DsDomain

Installed = pytest.importorskip("driftdomain.installed", reason="driftdomain is not importable").Installed


@pytest.fixture(scope="module")
def domain():
    """The driftspec domain as dd reads it, with ds's mapping."""
    installed = Installed()
    if not installed.dd().exists():
        pytest.skip(f"no dd at {installed.dd()}")
    read = subprocess.run([str(installed.dd()), "read", str(installed.domains() / "driftspec")], capture_output=True,
                          check=True)
    mapping = json.loads((installed.mappings() / "driftspec.json").read_text())
    return DsDomain(json.loads(read.stdout), mapping)


class TestDsEveryCode:
    def test_every_code_the_domain_checks_generates_in_its_modules_none_refused(self, domain):
        """REQ-01434-1: the 15 codes, each generated as ds's checker class of every module its checks are over."""
        codes = sorted({c["code"] for c in domain.domain["checks"]})
        modules = sorted({e["module"][0] for e in domain.entities.values() if e.get("module")})
        generated = {}
        for code in codes:
            for module in modules:
                checks = DsChecks(domain, "Checks", module)
                if any(c["code"] == code and checks.within(c) for c in domain.domain["checks"]):
                    checks.functions(code)  # raises, named, a form ds checks have not
                    generated.setdefault(code, []).append(module)
        assert len(codes) == 15
        assert sorted(generated) == codes
