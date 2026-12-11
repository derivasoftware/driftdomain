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

    def test_a_tie_by_shared_values_indexes_the_variable_under_each_and_walks_the_union_of_buckets(self, model):
        shared = {"call": "intersects", "args": [{"path": ["a", "tags"]}, {"path": ["b", "tags"]}]}
        c = {"code": "W-SHARED", "severity": "warning", "for": [{"var": "a", "entity": "item"}, {"var": "b", "entity": "item"}],
             "where": {"op": "and", "l": {"call": "written", "args": [{"path": ["a", "note"]}]}, "r": shared},
             "assert": {"mode": "always", "expr": {"lit": True}}, "message": "{a} {b}"}
        text = Checks(Expressions(model, Members(model))).check("t", c, 4)
        assert "std::map<std::string, std::vector<int>> idx_4_b;" in text
        assert "try { for (const auto& k : drift::dd::store::Values::unique(get_t_item_tags(v_b))) idx_4_b[k].push_back(v_b); }" in text
        assert ("for (int v_b : [&]() { std::vector<int> out; try { for (const auto& k : get_t_item_tags(v_a)) { "
                "auto it = idx_4_b.find(k); if (it != idx_4_b.end()) out.insert(out.end(), it->second.begin(), "
                "it->second.end()); } } catch (const drift::dd::store::Skip&) {} "
                "return drift::dd::store::Values::unique(std::move(out)); }()) {") in text

    def test_a_shared_values_tie_inside_an_or_scans_the_kind(self, model):
        shared = {"call": "intersects", "args": [{"path": ["a", "tags"]}, {"path": ["b", "tags"]}]}
        c = {"code": "W-SHARED", "severity": "warning", "for": [{"var": "a", "entity": "item"}, {"var": "b", "entity": "item"}],
             "where": {"op": "or", "l": {"call": "written", "args": [{"path": ["a", "note"]}]}, "r": shared},
             "assert": {"mode": "always", "expr": {"lit": True}}, "message": "{a} {b}"}
        text = Checks(Expressions(model, Members(model))).check("t", c, 5)
        assert "idx_5_b" not in text and "for (int v_b = 0; v_b < static_cast<int>(instances.size()); ++v_b) {" in text

    def test_an_element_binding_walks_the_names_the_bound_variables_ref_writes(self, model):
        c = {"code": "N-USES", "severity": "note", "for": [{"var": "a", "entity": "item"}, {"var": "b", "in": {"path": ["a", "uses"]}}],
             "message": "{a} uses {b}"}
        text = Checks(Expressions(model, Members(model))).check("t", c, 3)
        assert ('    try { for (const std::string& v_b_name : wrote(v_a, "uses")) '
                'if (const int v_b = named(rel_t_item_uses.targets(v_a), v_b_name); true) {') in text
        assert '(v_b >= 0 ? shown(v_b, "t") : v_b_name)' in text  # a name nothing holds is written as it is

    def test_a_variable_bound_by_a_written_name_is_so_only_in_its_own_check(self, model):
        # DS-1110: E-MSG-ARITY binds o by a written name; a later check over plain instances binding o shows it as one
        checks = Checks(Expressions(model, Members(model)))
        checks.check("t", {"code": "N-USES", "severity": "note", "for": [{"var": "a", "entity": "item"}, {"var": "b", "in": {"path": ["a", "uses"]}}],
                           "message": "{a} uses {b}"}, 3)
        text = checks.check("t", {"code": "N-ITEM", "severity": "note", "for": [{"var": "b", "entity": "item"}], "message": "{b}"}, 4)
        assert "v_b_name" not in text and 'shown(v_b, "t")' in text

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

    def test_a_group_binding_groups_its_kind_by_a_key_in_order_of_first_appearance(self, model):
        c = {"code": "W-TWICE", "severity": "warning",
             "for": [{"var": "g", "groups": {"entity": "item", "member": "i", "by": {"path": ["i", "note"]}}}],
             "where": {"op": ">", "l": {"call": "count", "args": [{"path": ["g"]}]}, "r": {"lit": 1}},
             "values": {"all": {"call": "join", "args": [{"path": ["g"]}, {"lit": ", "}]}}, "message": "{all}"}
        text = Checks(Expressions(model, Members(model))).check("t", c, 7)
        assert "std::vector<drift::dd::store::Group> of_v_g;" in text
        assert "key = get_t_item_note(m_i);" in text and "continue;  // no key: in no group" in text
        assert "for (const drift::dd::store::Group& v_g : of_v_g) {" in text
        assert "static_cast<int>(v_g.names.size())" in text and "Values::join(v_g.names, " in text
        assert 'report("W-TWICE", "warning", v_g.at, ' in text  # a group is reported at its first member

    def test_a_cycle_binding_walks_its_refs_cycles(self, model):
        c = {"code": "E-CYCLE", "severity": "error", "for": [{"var": "c", "cycles": {"entity": "item", "ref": "uses"}}],
             "message": "cycle"}
        text = Checks(Expressions(model, Members(model))).check("t", c, 8)
        assert 'drift::dd::store::Cycles(*this).of(of_v_c, rel_t_item_uses, "uses")' in text
        with pytest.raises(ValueError, match="cycles over t:item: it has no ref note"):
            Checks(Expressions(model, Members(model))).check("t", dict(c, **{"for": [{"var": "c", "cycles": {"entity": "item", "ref": "note"}}]}), 8)

    def test_place_at_writes_the_finding_where_the_closing_ref_or_an_entity_is_else_at_its_subject(self, model):
        """DS-1048: closing(c), the cycle's place when written, else its subject; an entity's line, its subject when
        the entity reads an absent; a place that is no instance is refused, named."""
        cycle = {"code": "E-CYCLE", "severity": "error", "message": "cycle",
                 "for": [{"var": "c", "cycles": {"entity": "item", "ref": "uses"}}],
                 "place": {"call": "closing", "args": [{"path": ["c"]}]}}
        text = Checks(Expressions(model, Members(model))).check("t", cycle, 8)
        assert 'if (v_c.placed) report_placed("E-CYCLE", "error", v_c.at, v_c.file, v_c.line, ' in text
        assert 'else report("E-CYCLE", "error", v_c.at, ' in text
        one = {"code": "N-AT", "severity": "note", "message": "m",
               "for": [{"var": "a", "entity": "item"}, {"var": "b", "in": {"path": ["a", "uses"]}}]}
        text = Checks(Expressions(model, Members(model))).check("t", dict(one, place={"path": ["b"]}), 9)
        assert "int placed = v_a;" in text and "placed = drift::dd::store::StoreBase::entity(v_b);" in text
        assert 'report_at("N-AT", "note", v_a, placed, ' in text
        with pytest.raises(ValueError, match="N-AT: place at a text, which is no instance"):
            Checks(Expressions(model, Members(model))).check("t", dict(one, place={"path": ["a", "note"]}), 9)

    def test_report_at_names_the_subject_an_entity_or_a_refs_owner(self, model):
        base = {"code": "N-AT", "severity": "note", "message": "m",
                "for": [{"var": "g", "groups": {"entity": "item", "member": "i", "by": {"path": ["i", "note"]}}},
                        {"var": "d", "in": {"call": "rest", "args": [{"path": ["g"]}]}}]}
        text = Checks(Expressions(model, Members(model))).check("t", dict(base, subject={"path": ["d"]}), 9)
        assert 'report("N-AT", "note", v_d, ' in text
        assert "for (int v_d : drift::dd::store::Values::rest(v_g.ids))" in text
        one = {"code": "N-AT", "severity": "note", "message": "m", "for": [{"var": "a", "entity": "item"}]}
        assert 'report("N-AT", "note", v_a, ' in Checks(Expressions(model, Members(model))).check("t", dict(one, subject={"path": ["a", "uses"]}), 9)
        with pytest.raises(ValueError, match="N-AT: report at a text, which is no instance"):
            Checks(Expressions(model, Members(model))).check("t", dict(one, subject={"path": ["a", "note"]}), 9)
