"""DsForms (DS-1379): a flag against true and a count against zero, as a diagnostic writes them, in ds's own forms."""
from driftdomain.ir.dsforms import DsForms

__covers__ = (DsForms,)

FLAG = {"path": ["c", "dataclass"]}
COUNT = {"quant": "count", "in": {"path": ["c", "governs"]}, "var": "r", "where": {"path": ["r", "extension"]}}
ANY = {**COUNT, "quant": "any"}


def equal(left, right, op="=="):
    return {"op": op, "l": left, "r": right}


def plain(e: dict) -> dict:
    return DsForms.plain(e, e["op"])


class TestDsForms:
    def test_a_flag_equal_to_true_is_the_flag(self):
        assert plain(equal(FLAG, {"lit": True})) == FLAG

    def test_a_count_against_zero_is_whether_there_is_any(self):
        assert plain(equal(COUNT, {"lit": 0})) == plain(equal({"lit": 0}, COUNT)) == {"op": "not", "e": ANY}
        assert plain(equal(COUNT, {"lit": 0}, "!=")) == ANY
        reached = {**COUNT, "in": {"call": "closure", "args": [{"path": ["c", "governs"]}]}}
        assert plain(equal(reached, {"lit": 0})) == {"op": "not", "e": {**reached, "quant": "any"}}

    def test_anything_else_is_left_as_it_is(self):
        params = {**COUNT, "in": {"path": ["o", "params"]}}
        for e in (equal(COUNT, {"lit": 1}), equal(params, {"lit": 0}), equal(FLAG, {"lit": "a"}), equal(FLAG, {"lit": True}, "!=")):
            assert plain(e) is e
