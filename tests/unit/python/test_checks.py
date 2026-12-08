import pytest

from driftdomain.ir.checks import Checks
from driftdomain.ir.expressions import Expressions
from driftdomain.ir.members import Members

__covers__ = (Checks,)


class TestChecks:
    def test_a_check_loops_over_its_kind_and_reports_where_its_assertion_breaks(self, model):
        domain, c = model.checks[0]
        text = Checks(Expressions(model, Members(model))).check(domain, c, 0)
        assert text.startswith("void Store::check_0() {  // W-UNUSED")
        assert "for (int v_i = 0; v_i < static_cast<int>(instances.size()); ++v_i) {" in text
        assert "if (!(at(v_i).kind == 0 || at(v_i).kind == 1)) continue;" in text
        assert 'if (w && b) report("W-UNUSED", "warning", v_i,' in text

    def test_a_second_variable_tied_through_a_ref_walks_its_index(self, model):
        c = {"code": "W-PAIR", "severity": "warning", "for": [{"var": "a", "entity": "item"}, {"var": "b", "entity": "item"}],
             "where": {"op": "==", "l": {"path": ["a", "uses"]}, "r": {"path": ["b"]}},
             "assert": {"mode": "always", "expr": {"lit": True}}, "message": "{a} {b}"}
        text = Checks(Expressions(model, Members(model))).check("t", c, 1)
        assert "for (int v_b : rel_t_item_uses.targets(v_a)) {" in text

    def test_a_tie_on_a_computed_key_indexes_the_variable_once(self, model):
        c = {"code": "W-SAME", "severity": "warning", "for": [{"var": "a", "entity": "item"}, {"var": "b", "entity": "item"}],
             "where": {"op": "==", "l": {"path": ["a", "note"]}, "r": {"path": ["b", "note"]}},
             "assert": {"mode": "always", "expr": {"lit": True}}, "message": "{a} {b}"}
        text = Checks(Expressions(model, Members(model))).check("t", c, 2)
        assert "std::map<std::string, std::vector<int>> idx_2_b;" in text

    def test_an_element_binding_walks_what_the_bound_variables_ref_reaches(self, model):
        c = {"code": "N-USES", "severity": "note", "for": [{"var": "a", "entity": "item"}, {"var": "b", "in": {"path": ["a", "uses"]}}],
             "message": "{a} uses {b}"}
        text = Checks(Expressions(model, Members(model))).check("t", c, 3)
        assert "    for (int v_b : rel_t_item_uses.targets(v_a)) {" in text

    def test_an_element_binding_over_what_is_no_ref_is_refused(self, model):
        c = {"code": "N-TAGS", "severity": "note", "for": [{"var": "a", "entity": "item"}, {"var": "t", "in": {"path": ["a", "tags"]}}],
             "message": "{a}"}
        with pytest.raises(ValueError, match=r"\(list\): the generator binds over a ref only"):
            Checks(Expressions(model, Members(model))).check("t", c, 4)

    def test_a_check_with_no_assertion_reports_every_binding_its_where_takes(self, model):
        c = {"code": "N-ITEM", "severity": "note", "for": [{"var": "a", "entity": "item"}], "message": "{a}"}
        assert "const bool b = true;" in Checks(Expressions(model, Members(model))).check("t", c, 5)
