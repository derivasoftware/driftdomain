import pytest

from driftdomain.ir.members import Members
from driftdomain.ir.model import Model
from driftdomain.ir.rule_language import RuleLanguage

__covers__ = (RuleLanguage,)


@pytest.fixture
def rules_model(small):
    """The small IR with a rule kind (its for and holds are clauses) and a definition kind (parameters, if)."""
    entities = small["domains"][0]["entities"]
    entities.append({"name": "rule", "parent": "static", "traits": [], "attributes": [
        {"name": "for", "type": "text", "optional": True, "clause": "for", "rules": []},
        {"name": "holds", "type": "text", "optional": True, "clause": "holds", "rules": []}], "refs": [], "rules": []})
    entities.append({"name": "definition", "parent": "static", "traits": [], "attributes": [
        {"name": "parameters", "type": "names", "optional": False, "default": [], "clause": "parameters", "rules": []},
        {"name": "if", "type": "text", "optional": True, "clause": "if", "rules": []}], "refs": [], "rules": []})
    return Model(small)


def language(model: Model) -> RuleLanguage:
    return RuleLanguage(model, Members(model))


class TestRuleLanguage:
    def test_a_domain_with_no_clause_generates_nothing(self, model):
        assert not language(model).any()
        assert language(model).code() == ("", "")
        assert language(model).capture() == ""

    def test_a_kind_with_a_for_or_an_if_clause_is_a_formula(self, rules_model):
        assert [k.qname for k in language(rules_model).formulas()] == ["t:rule", "t:definition"]

    def test_the_kinds_and_refs_are_written_as_the_engine_fills_them(self, rules_model):
        rl = language(rules_model)
        assert [r.name for r in rl.refs()] == ["uses"]  # special's uses is item's, once
        kinds = rl.kinds()
        assert '{"special", 0, {' in kinds  # its parent, item, is the first kind
        assert '{"status", false, true, {"draft", "approved"}}' in kinds
        assert '{"uses", 0}' in kinds
        assert rl.ref_rows() == '    {"uses", "used-by", false, false, {0}},'

    def test_each_formula_reads_its_clauses_from_its_typed_value(self, rules_model):
        body, decl = language(rules_model).code()
        assert decl == "void rule_language();"
        assert 'if (v.for_) w.clauses["for"] = *v.for_;' in body
        assert "for (const auto& p : v.parameters) w.parameters.push_back(p);" in body
        assert 'if (v.if_) w.clauses["if"] = *v.if_;' in body
        assert body.count("w.rule = true;") == 1 and body.count("w.rule = false;") == 1

    def test_a_formulas_clause_lines_place_what_is_said_of_its_parts(self, rules_model):
        rl = language(rules_model)
        assert 'rule_clauses.emplace(rule_written.size() - 1, std::move(*c));' in rl.capture()
        body, _ = rl.code()
        assert "w.lines = drift::dd::store::rules::ClauseLines::of(lines->second);" in body
        assert "report_placed(f.code, severity, subject, f.place.file, f.place.line, f.message);" in body
