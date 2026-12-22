"""Which domain a document holds (DS-1379): what it says, wherever it is written and however it is drawn."""
from driftdomain.fingerprint import DomainFingerprint

__covers__ = (DomainFingerprint,)

DOCUMENT = {"ir": "dd-ir/0", "domains": [{"name": "zoo", "enums": [{"name": "diet", "values": ["meat", "plants"], "location": {"file": "zoo.dd", "line": 5}}]}]}


def domain(**enum) -> dict:
    return {"ir": "dd-ir/0", "domains": [{"name": "zoo", "enums": [{"name": "diet", "values": ["meat", "plants"], **enum}]}]}


class TestDomainFingerprint:
    def test_is_the_same_wherever_the_domain_is_written_and_however_it_is_drawn(self):
        same = DomainFingerprint.of(DOCUMENT)
        assert same == DomainFingerprint.of(domain()) == DomainFingerprint.of(domain(location={"file": "a.dd", "line": 9}, clauses=[["enum", "diet"]]))
        assert same == DomainFingerprint.of({**DOCUMENT, "styles": [{"text": "entity { }"}]})

    def test_is_another_when_the_domain_says_anything_else(self):
        assert DomainFingerprint.of(domain(values=["plants", "meat"])) != DomainFingerprint.of(DOCUMENT)
        assert DomainFingerprint.of(domain(meaning="what it eats")) != DomainFingerprint.of(DOCUMENT)
