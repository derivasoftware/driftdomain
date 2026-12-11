import pytest

from driftdomain.ir.expressions import Expressions
from driftdomain.ir.members import Members

__covers__ = (Expressions,)

ENV = {"": ("id", "t:item"), "i": ("v_i", "t:item")}


@pytest.fixture
def x(model):
    return Expressions(model, Members(model))


class TestExpressions:
    def test_literals_keep_their_type(self, x):
        assert x.literal(True) == ("true", ("bool",))
        assert x.literal(3) == ("3", ("int",))
        assert x.literal(["a"]) == ('std::vector<std::string>{std::string("a")}', ("list", "list<text>"))

    def test_an_enum_literal_compared_on_the_left_is_mirrored(self, x):
        code, t = x.expr({"op": "<", "l": {"enum": "approved"}, "r": {"path": ["status"]}}, ENV, "t")
        assert code == "(get_t_item_status(id) > ::t::Status::approved)" and t == ("bool",)

    def test_an_entity_in_a_set_is_a_containment(self, x):
        code, _ = x.expr({"op": "==", "l": {"path": ["i"]}, "r": {"path": ["uses"]}}, ENV, "t")
        assert code == "drift::dd::store::StoreBase::contains(rel_t_item_uses.targets(id), v_i)"

    def test_a_set_is_compared_only_for_equality_with_an_entity(self, x):
        with pytest.raises(ValueError, match="a set is only compared by == or !="):
            x.expr({"op": "<", "l": {"path": ["uses"]}, "r": {"path": ["i"]}}, ENV, "t")

    def test_a_step_reads_an_attribute_a_ref_or_an_inverse(self, x):
        assert x.path(["i", "note"], ENV) == ("get_t_item_note(v_i)", ("text",))
        assert x.path(["i", "uses"], ENV) == ("rel_t_item_uses.targets(v_i)", ("set", "t:item"))
        assert x.path(["i", "used-by"], ENV) == ("rel_t_item_uses.sources(v_i)", ("set", "t:item"))

    def test_a_step_to_nothing_is_refused(self, x):
        with pytest.raises(ValueError, match="t:item has no attribute or ref colour"):
            x.path(["colour"], ENV)

    def test_and_or_implies_evaluate_both_sides(self, x):
        code, _ = x.expr({"op": "implies", "l": {"lit": True}, "r": {"lit": False}}, ENV, "t")
        assert code == "([&] { const bool l = true; const bool r = false; return !l || r; }())"

    def test_a_message_fills_each_key_once(self, x):
        assert x.keys("{a} and {b.c} and {a}") == ["a", "b.c"]
        msg = x.message("{name} is {i.status}", ENV, "t", {})
        assert 'if (k == "name")' in msg and 'if (k == "i.status")' in msg

    def test_a_value_a_message_cannot_write_is_refused(self, x):
        with pytest.raises(ValueError, match="a message cannot write a enumlit"):
            x.text_of("x", ("enumlit",), "t")

    def test_an_attribute_read_through_several_kinds_takes_each_kinds_getter(self, x):
        code, typ = x.step("v_i", "t:special|t:item", "note")
        assert code == ("((at(v_i).kind == 1) ? get_t_special_note(v_i) : ((at(v_i).kind == 0 || at(v_i).kind == 1) ? "
                        "get_t_item_note(v_i) : throw drift::dd::store::Skip{}))") and typ == ("text",)

    def test_an_attribute_one_of_several_kinds_lacks_reads_as_absent_there(self, small):
        """DS-1108: as Evaluator::attributeValue, an instance of a kind that does not declare it reads it as absent."""
        from driftdomain.ir.model import Model

        small["domains"][0]["entities"][1]["attributes"].append({"name": "badge", "type": "text", "optional": True})
        model = Model(small)
        code, typ = Expressions(model, Members(model)).step("v_i", "t:item|t:special", "badge")
        assert code == "((at(v_i).kind == 1) ? get_t_special_badge(v_i) : throw drift::dd::store::Skip{})" and typ == ("text",)

    def test_an_attribute_none_of_several_kinds_has_is_refused(self, x):
        with pytest.raises(ValueError, match=r"t:item\|t:special reads nothing-here, which none of them has"):
            x.step("v_i", "t:item|t:special", "nothing-here")


class TestExpressionsAcross:
    def test_an_inverse_several_relations_share_reads_their_union(self):
        from types import SimpleNamespace as R

        assert Expressions.across([R(table="rel_a")], "sources", "v_x") == "rel_a.sources(v_x)"
        assert Expressions.across([R(table="rel_a"), R(table="rel_b")], "sources", "v_x") == \
            "drift::dd::store::Relation::sources_of({&rel_a, &rel_b}, v_x)"


class TestExpressionsKeys:
    def test_a_doubled_brace_is_no_key(self):
        assert Expressions.keys("{k} {o} write {{ ... }} with {n} {k}") == ["k", "o", "n"]
        assert Expressions.keys("{{a}} {b") == []


class TestExpressionsAmong:
    ENV = {"v": ("v_v", "t:item"), "": ("v_v", "t:item")}

    def among(self, model, l, r):
        return Expressions(model, Members(model)).expr({"op": "in", "l": l, "r": r}, self.ENV, "t")

    def test_in_finds_a_value_in_a_list_an_entity_by_name_and_an_entity_in_a_set(self, model):
        assert self.among(model, {"path": ["v", "note"]}, {"path": ["v", "tags"]})[0] == \
            "drift::dd::store::Values::among(get_t_item_tags(v_v), get_t_item_note(v_v))"
        assert self.among(model, {"path": ["v"]}, {"path": ["v", "tags"]})[0] == \
            "drift::dd::store::Values::among(get_t_item_tags(v_v), at(v_v).name)"
        assert self.among(model, {"path": ["v"]}, {"path": ["v", "uses"]})[0] == \
            "drift::dd::store::StoreBase::contains(rel_t_item_uses.targets(v_v), v_v)"

    def test_what_is_no_member_of_its_kind_is_in_nothing(self, model):
        code, t = self.among(model, {"lit": 3}, {"path": ["v", "tags"]})
        assert t == ("bool",) and code.endswith(", false)")


class TestExpressionsRecords:
    ENV = {"t": ("v_t", ("json",)), "v": ("v_v", "t:item"), "": ("v_v", "t:item")}

    def test_a_records_field_its_text_and_its_comparisons_read_as_the_engines_literals(self, model):
        x = Expressions(model, Members(model))
        assert x.expr({"path": ["t", "to"]}, self.ENV, "t") == ('drift::dd::store::Values::field(v_t, "to")', ("json",))
        assert x.text_of("c", ("json",), "t") == "drift::dd::store::Values::textOf(c)"
        code, _ = x.expr({"op": "==", "l": {"path": ["t", "left"]}, "r": {"lit": "ghost"}}, self.ENV, "t")
        assert code.startswith('drift::dd::store::Values::compare("==", drift::dd::store::Ojson(drift::dd::store::Values::field(v_t, "left")), ')
        code, _ = x.expr({"op": "in", "l": {"path": ["t", "to"]}, "r": {"path": ["v", "tags"]}}, self.ENV, "t")
        assert code == 'drift::dd::store::Values::amongJson(get_t_item_tags(v_v), drift::dd::store::Values::field(v_t, "to"))'
        with pytest.raises(ValueError, match="a record's value compared with a set"):
            x.expr({"op": "==", "l": {"path": ["t", "to"]}, "r": {"path": ["v", "uses"]}}, self.ENV, "t")

    def test_a_records_list_value_is_walked_member_by_member(self, model):
        head, kind = Expressions(model, Members(model)).elements({"path": ["t", "literals"]}, self.ENV, "t", "v_l")
        assert head == 'for (const drift::dd::store::Ojson& v_l : drift::dd::store::Values::items(drift::dd::store::Values::field(v_t, "literals")))'
        assert kind == ("json",)


    def test_a_variable_bound_over_a_set_shows_no_name_a_ref_binding_left_before(self, model):
        """DS-958: one Expressions makes every check of a domain; a ref binding writes v_m_name for its open targets,
        and a later check that binds m over a set must not show that name, which its loop never declares."""
        x = Expressions(model, Members(model))
        x.elements({"path": ["v", "uses"]}, self.ENV, "t", "v_m")
        assert x.text_of("v_m", ("entity", "t:item"), "t") == '(v_m >= 0 ? shown(v_m, "t") : v_m_name)'
        head, _ = x.elements({"call": "closure", "args": [{"path": ["v", "uses"]}]}, self.ENV, "t", "v_m")
        assert head.startswith("for (int v_m : closure_t_item_uses(")
        assert x.text_of("v_m", ("entity", "t:item"), "t") == 'shown(v_m, "t")'

class TestExpressionsDescendants:
    def test_an_attribute_only_a_derived_kind_declares_is_read_by_the_instances_kind_and_absent_otherwise(self, small):
        from driftdomain.ir.model import Model

        small["domains"][0]["entities"][1]["attributes"] = [{"name": "code", "type": "text", "optional": True, "rules": []}]
        model = Model(small)
        code, typ = Expressions(model, Members(model)).expr({"path": ["i", "code"]}, ENV, "t")
        assert typ == ("text",)
        assert code == "(at(v_i).kind == 1 ? get_t_special_code(v_i) : throw drift::dd::store::Skip{})"

    def test_an_attribute_no_derived_kind_declares_is_refused(self, x):
        with pytest.raises(ValueError, match="t:item has no attribute or ref nothing"):
            x.expr({"path": ["i", "nothing"]}, ENV, "t")
