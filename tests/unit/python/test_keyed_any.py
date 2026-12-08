import pytest

from driftdomain.ir.expressions import Expressions
from driftdomain.ir.keyed_any import KeyedAny
from driftdomain.ir.members import Members

__covers__ = (KeyedAny,)

ENV = {"v": ("v_v", "t:item"), "": ("v_v", "t:item")}


@pytest.fixture
def x(model):
    return Expressions(model, Members(model))


def any_where(where):
    return {"quant": "any", "entity": "item", "var": "o", "where": where}


SAME_TAGS = {"call": "same", "args": [{"path": ["o", "tags"]}, {"path": ["v", "tags"]}]}
OTHER = {"op": "!=", "l": {"path": ["o"]}, "r": {"path": ["v"]}}


class TestKeyedAny:
    def test_an_any_whose_where_ties_a_members_list_to_the_outside_walks_its_bucket_only(self, x):
        code, _ = x.quantifiers.quantifier(any_where({"op": "and", "l": OTHER, "r": SAME_TAGS}), ENV, "t")
        assert "for (int q1_o : b_q1_o)" in code and "instances.size()" not in code
        assert "k = drift::dd::store::Values::unique(get_t_item_tags(v_v));" in code
        index = next(h for h in x.members.helpers if "Store::any_index_t_item_tags_same()" in h)
        assert "if (!(at(m).kind == 0 || at(m).kind == 1)) continue;" in index
        assert "idx[drift::dd::store::Values::unique(get_t_item_tags(m))].push_back(m);" in index

    def test_an_equality_either_way_round_ties_by_the_value_itself(self, x):
        eq = {"op": "==", "l": {"path": ["v", "note"]}, "r": {"path": ["o", "note"]}}
        code, _ = x.quantifiers.quantifier(any_where(eq), ENV, "t")
        assert "std::string k; try { k = (get_t_item_note(v_v)); }" in code
        assert any("std::map<std::string, std::vector<int>>& Store::any_index_t_item_note_eq()" in h for h in x.members.helpers)

    def test_an_any_tied_by_no_conjunct_an_or_or_a_tie_to_itself_scans_the_kind(self, x):
        for where in (OTHER, {"op": "or", "l": OTHER, "r": SAME_TAGS},
                      {"call": "same", "args": [{"path": ["o", "tags"]}, {"path": ["o", "tags"]}]}):
            code, _ = x.quantifiers.quantifier(any_where(where), ENV, "t")
            assert "for (int q" in code and "instances.size()" in code and "b_q" not in code

    def test_an_all_is_never_keyed_a_member_outside_the_bucket_decides_it(self, x):
        code, _ = x.quantifiers.quantifier({**any_where(SAME_TAGS), "quant": "all"}, ENV, "t")
        assert "b_q" not in code

    def test_a_tie_is_same_or_equality_of_one_of_the_variables_members(self):
        assert KeyedAny.tie(SAME_TAGS, "o") == ("tags", {"path": ["v", "tags"]}, True)
        assert KeyedAny.tie({"op": "==", "l": {"path": ["v", "note"]}, "r": {"path": ["o", "note"]}}, "o") == (
            "note", {"path": ["v", "note"]}, False)
        assert KeyedAny.tie({"op": "==", "l": {"path": ["o", "note"]}, "r": {"path": ["o", "owner"]}}, "o") is None
        assert KeyedAny.tie(OTHER, "o") is None

    def test_the_key_is_of_one_type_on_both_sides_or_there_is_none(self, x):
        k = KeyedAny(x)
        assert k.key_type(("set", "t:item"), ("set", "t:item"), True) == "std::vector<int>"
        assert k.key_type(("list", "list<text>"), ("list", "list<text>"), True) == "std::vector<std::string>"
        assert k.key_type(("text",), ("text",), False) == "std::string"
        assert k.key_type(("text",), ("int",), False) is None
        assert k.key_type(("enum", "t:status"), ("enum", "t:status"), False) is None
