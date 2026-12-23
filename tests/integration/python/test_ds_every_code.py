"""The ds generator against the driftspec domain whole (DS-1063): every code the domain checks generates, in each module
whose kinds its checks are over, and none is refused: 20 of 20 (W-FIELD-VALUE DS-1109, W-CST-NO-VERIFICATION DS-1108, W-DIAGRAM-NEIGHBOURS DS-1107, W-OPERATION-NO-BEHAVIOUR DS-1110,
W-INTERFACE-SIGNATURE DS-958), the measure state-0.1.48 took by hand made a test. The
domain is read by dd (the wheel's or a checkout's build/dd); skips saying why when there is none."""
import json
import subprocess

import pytest

from driftdomain.ir.dschecks import DsChecks
from driftdomain.ir.dsdomain import DsDomain

Installed = pytest.importorskip("driftdomain.installed", reason="driftdomain is not importable").Installed


@pytest.fixture(scope="module")
def domain(driftspec):
    """The driftspec domain as dd reads it, with ds's mapping (driftspec's, at driftspec.pin)."""
    installed = Installed()
    if not installed.dd().exists():
        pytest.skip(f"no dd at {installed.dd()}")
    read = subprocess.run([str(installed.dd()), "read", str(driftspec / "domains" / "driftspec")], capture_output=True,
                          check=True)
    mapping = json.loads((driftspec / "mappings" / "driftspec.json").read_text(encoding="utf-8"))
    return DsDomain(json.loads(read.stdout), mapping)


class TestDsEveryCode:
    def test_every_code_the_domain_checks_generates_in_its_modules_none_refused(self, domain):
        """REQ-01434-1: the 20 codes, each generated as ds's checker class of every module its checks are over."""
        codes = sorted({c["code"] for c in domain.domain["checks"]})
        modules = sorted({e["module"][0] for e in domain.entities.values() if e.get("module")})
        generated = {}
        for code in codes:
            for module in modules:
                checks = DsChecks(domain, "Checks", module)
                if any(c["code"] == code and checks.within(c) for c in domain.domain["checks"]):
                    checks.functions(code)  # raises, named, a form ds checks have not
                    generated.setdefault(code, []).append(module)
        assert len(codes) == 20
        assert sorted(generated) == codes

    def test_all_generates_w_field_unknown_as_one_class_over_every_kind_of_ds_needing_no_step(self, domain):
        """REQ-01335-1, REQ-01435-1 (DS-1106): --only all takes W-FIELD-UNKNOWN's checks over every module's kinds as one
        class: each kind of ds the domain has, once, and no step needed, a step writing only fields ds declares."""
        from driftdomain.ir.dsgenerator import DsGenerator

        files = DsGenerator(domain, "all", "FieldChecks", ["W-FIELD-UNKNOWN"], "domains/driftspec").files()
        assert sorted(files) == ["include/drift/ds/check/FieldChecks.hpp", "src/ds/check/FieldChecks.cpp"]
        source = files["src/ds/check/FieldChecks.cpp"]
        cased = [line.strip()[len("case model::Kind::"):-1] for line in source.splitlines()
                 if line.strip().startswith("case model::Kind::")]
        every = {domain.kind(e) for e in domain.entities if domain.kind(e)}
        assert sorted(cased) == sorted(every) and len(cased) == len(set(cased))
        assert "FieldChecks::needs() { return {}; }" in source
