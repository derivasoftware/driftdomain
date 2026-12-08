import pytest

from driftdomain.ir.expressions import Expressions
from driftdomain.ir.joins import Joins
from driftdomain.ir.members import Members

__covers__ = (Joins,)


@pytest.fixture
def joins(model):
    j = Joins(Expressions(model, Members(model)))
    j.pending = {"a": "t:item", "b": "t:item"}
    return j


def eq(l, r):
    return {"op": "==", "l": {"path": l}, "r": {"path": r}}


class TestJoins:
    def test_an_and_is_flattened_into_its_terms(self):
        e = {"op": "and", "l": {"op": "and", "l": {"lit": 1}, "r": {"lit": 2}}, "r": {"lit": 3}}
        assert Joins.conjuncts(e) == [{"lit": 1}, {"lit": 2}, {"lit": 3}]
        assert Joins.conjuncts(None) == []

    def test_a_variable_reached_through_a_ref_walks_its_forward_index(self, joins):
        assert joins.walk_by_index("b", eq(["a", "uses"], ["b"]), {"a": ("v_a", "t:item")}) == "rel_t_item_uses.targets(v_a)"

    def test_a_variable_whose_ref_reaches_a_bound_one_walks_the_backward_index(self, joins):
        assert joins.walk_by_index("b", eq(["a"], ["b", "uses"]), {"a": ("v_a", "t:item")}) == "rel_t_item_uses.sources(v_a)"

    def test_no_tie_walks_every_instance(self, joins):
        assert joins.walk_by_index("b", {"lit": True}, {"a": ("v_a", "t:item")}) is None

    def test_the_variables_an_expression_reads(self):
        assert Joins.vars_of({"op": "==", "l": {"path": ["a", "x"]}, "r": [{"path": ["c"]}]}, {"a", "b"}) == {"a"}

    def test_an_equality_on_computed_keys_is_a_hash_join(self, joins):
        c = {"where": eq(["a", "note"], ["b", "note"]), "assert": {"mode": "always", "expr": {"lit": True}}}
        assert joins.hash_join("b", c, ["a"], {"a", "b"}) == ({"path": ["b", "note"]}, {"path": ["a", "note"]})
