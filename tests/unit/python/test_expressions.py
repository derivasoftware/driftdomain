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
        assert code == "((at(v_i).kind == 1) ? get_t_special_note(v_i) : get_t_item_note(v_i))" and typ == ("text",)

    def test_an_attribute_one_of_several_kinds_lacks_is_refused(self, x):
        with pytest.raises(ValueError, match=r"t:item\|t:special reads nothing-here, which t:item does not have"):
            x.step("v_i", "t:item|t:special", "nothing-here")


class TestExpressionsAcross:
    def test_an_inverse_several_relations_share_reads_their_union(self):
        from types import SimpleNamespace as R

        assert Expressions.across([R(table="rel_a")], "sources", "v_x") == "rel_a.sources(v_x)"
        assert Expressions.across([R(table="rel_a"), R(table="rel_b")], "sources", "v_x") == \
            "drift::dd::store::Relation::sources_of({&rel_a, &rel_b}, v_x)"
