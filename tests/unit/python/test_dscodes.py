import copy

import pytest

from driftdomain.ir.dscodes import DsCodes
from driftdomain.ir.dsdomain import DsDomain

from conftest import DS_MAPPING, DS_SMALL

__covers__ = (DsCodes,)

SEVERITIES = [{"name": "error", "fails": True, "kept_apart": False, "editor": "error"},
              {"name": "warning", "fails": False, "kept_apart": False, "editor": "warning"},
              {"name": "coverage", "fails": False, "kept_apart": True, "editor": "information"}]
CODES = [{"code": "E-SYNTAX", "severity": "error", "meaning": "A file does not parse.", "fix": "Fix it."},
         {"code": "W-WALK-EMPTY", "severity": "warning", "meaning": "A walkthrough says \"nothing\".", "fix": "Give it a step.",
          "note": "a walkthrough with no step (DS-469)"},
         {"code": "W-REQ-NO-VERIFICATION", "severity": "coverage", "meaning": "Nothing verifies it: 0xE9 is é.", "fix": ""}]


def domain(codes=None, severities=None) -> DsDomain:
    ir = copy.deepcopy(DS_SMALL)
    ir["domains"][0]["codes"] = copy.deepcopy(CODES if codes is None else codes)
    ir["domains"][0]["severities"] = copy.deepcopy(SEVERITIES if severities is None else severities)
    return DsDomain(ir, copy.deepcopy(DS_MAPPING))


class TestDsCodes:
    def test_the_enum_holds_one_value_per_code_in_the_domains_order_its_note_as_its_comment(self):
        text = DsCodes(domain()).header()
        body = text[text.index("enum class Code"):text.index("};")]
        assert body.split("\n")[1:] == [
            "  E_SYNTAX,",
            "  W_WALK_EMPTY,  ///< a walkthrough with no step (DS-469)",
            "  W_REQ_NO_VERIFICATION,",
            "  last_ = W_REQ_NO_VERIFICATION  ///< the last code, as driftcore's catalogue checks one row per code (DS-604)",
            ""]

    def test_the_catalogue_holds_one_row_per_code_in_the_domains_order_with_its_severity_meaning_and_fix(self):
        text = DsCodes(domain()).source()
        rows = [line.strip() for line in text.split("\n") if line.strip().startswith("{Code::")]
        assert rows == [
            '{Code::E_SYNTAX, "E-SYNTAX", Severity::error, "A file does not parse.", "Fix it."},',
            '{Code::W_WALK_EMPTY, "W-WALK-EMPTY", Severity::warning, "A walkthrough says \\"nothing\\".", "Give it a step."},',
            '{Code::W_REQ_NO_VERIFICATION, "W-REQ-NO-VERIFICATION", Severity::coverage, '
            '"Nothing verifies it: 0xE9 is \\u00e9.", ""},']
        assert "the catalogue is out of the order of Code at " in text
        assert "the catalogue does not hold one row per Code" in text

    def test_the_severity_table_holds_the_domains_rows_in_its_order(self):
        text = DsCodes(domain()).source()
        rows = [line.strip() for line in text.split("\n") if "// Severity::" in line]
        assert rows == ['{"error", true, false, "error"},  // Severity::error',
                        '{"warning", false, false, "warning"},  // Severity::warning',
                        '{"coverage", false, true, "information"},  // Severity::coverage']

    @pytest.mark.parametrize("text, written", [
        ("plain", '"plain"'), ('a "b" \\ c', '"a \\"b\\" \\\\ c"'), ("é", '"\\u00e9"'), ("\U0001F600", '"\\U0001f600"'),
        ("a\nb", '"a\\nb"'), ("a\tb", '"a\\011b"')])
    def test_a_text_is_an_ascii_literal_as_ds_writes_one(self, text, written):
        assert DsCodes.literal(text) == written

    @pytest.mark.parametrize("codes, severities, said", [
        ([], None, "the domain declares no code"),
        (None, [], "the domain declares no severity"),
        ([{"code": "X-SYNTAX", "severity": "error"}], None, "code X-SYNTAX is not written as ds prints a code"),
        ([{"code": "E-A", "severity": "error"}, {"code": "E-A", "severity": "error"}], None, "code E-A is declared twice"),
        ([{"code": "E-A", "severity": "fatal"}], None, "code E-A has severity fatal, which the domain declares no row of")])
    def test_what_ds_could_not_hold_is_refused_and_named(self, codes, severities, said):
        with pytest.raises(ValueError, match=said):
            DsCodes(domain(codes, severities)).files()

    def test_it_writes_the_enum_and_the_catalogue_where_ds_keeps_them(self):
        assert sorted(DsCodes(domain()).files()) == ["include/drift/ds/model/Code.hpp", "src/ds/model/Codes.cpp"]

    def test_a_value_is_the_code_with_dashes_as_underscores(self):
        assert DsCodes.value("W-REQ-NO-VERIFICATION") == "W_REQ_NO_VERIFICATION"
