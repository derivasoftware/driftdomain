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
        assert 'if (w && b) {' in text and 'report("W-UNUSED", "warning", v_i,' in text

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

    def test_an_element_binding_walks_the_names_the_bound_variables_ref_writes(self, model):
        c = {"code": "N-USES", "severity": "note", "for": [{"var": "a", "entity": "item"}, {"var": "b", "in": {"path": ["a", "uses"]}}],
             "message": "{a} uses {b}"}
        text = Checks(Expressions(model, Members(model))).check("t", c, 3)
        assert ('    try { for (const std::string& v_b_name : wrote(v_a, "uses")) '
                'if (const int v_b = named(rel_t_item_uses.targets(v_a), v_b_name); true) {') in text
        assert '(v_b >= 0 ? shown(v_b, "t") : v_b_name)' in text  # a name nothing holds is written as it is

    def test_an_element_binding_over_a_list_binds_its_values(self, model):
        c = {"code": "N-TAGS", "severity": "note", "for": [{"var": "a", "entity": "item"}, {"var": "t", "in": {"path": ["a", "tags"]}}],
             "message": "{a} {t}"}
        text = Checks(Expressions(model, Members(model))).check("t", c, 4)
        assert "    try { for (const auto& v_t : get_t_item_tags(v_a)) {" in text
        assert "    } } catch (const drift::dd::store::Skip&) {" in text  # an absent list skips this binding, not the check

    def test_an_element_binding_over_what_is_no_collection_is_refused(self, model):
        c = {"code": "N-NOTE", "severity": "note", "for": [{"var": "a", "entity": "item"}, {"var": "t", "in": {"path": ["a", "note"]}}],
             "message": "{a}"}
        with pytest.raises(ValueError, match="a binding ranges over a ref or a list, not a text"):
            Checks(Expressions(model, Members(model))).check("t", c, 4)

    def test_a_check_with_no_for_reports_once_with_no_subject(self, model):
        c = {"code": "W-NONE", "severity": "warning", "for": [],
             "assert": {"mode": "never", "expr": {"op": "not", "e": {"quant": "any", "entity": "item", "var": "o"}}}, "message": "none"}
        text = Checks(Expressions(model, Members(model))).check("t", c, 5)
        assert 'if (w && b) {' in text and 'report_free("W-NONE", "warning", ' in text
        assert "for (int v_" not in text

    def test_a_value_is_evaluated_before_the_finding_so_an_absent_one_drops_it(self, model):
        c = {"code": "N-NOTE", "severity": "note", "for": [{"var": "a", "entity": "item"}],
             "values": {"said": {"path": ["a", "note"]}}, "message": "{a} says {said}"}
        text = Checks(Expressions(model, Members(model))).check("t", c, 6)
        local = text.index("      const std::string val_said = get_t_item_note(v_a);")
        assert text.index("if (w && b) {") < local < text.index('report("N-NOTE"')  # inside the try: a Skip reports nothing
        assert "val_said" in text[text.index('report("N-NOTE"'):]

    def test_a_check_with_no_assertion_reports_every_binding_its_where_takes(self, model):
        c = {"code": "N-ITEM", "severity": "note", "for": [{"var": "a", "entity": "item"}], "message": "{a}"}
        assert "const bool b = true;" in Checks(Expressions(model, Members(model))).check("t", c, 5)
