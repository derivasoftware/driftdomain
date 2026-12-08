import pytest

from driftdomain.ir.calls import Calls
from driftdomain.ir.expressions import Expressions
from driftdomain.ir.members import Members

__covers__ = (Calls,)

ENV = {"": ("id", "t:item")}


@pytest.fixture
def x(model):
    return Expressions(model, Members(model))


class TestCalls:
    def test_a_call_the_generator_does_not_translate_is_refused(self, x):
        with pytest.raises(ValueError, match="no function closure"):
            x.calls.call({"call": "closure", "args": [{"path": ["uses"]}]}, ENV, "t")

    def test_empty_and_count_read_a_collection(self, x):
        assert x.calls.call({"call": "empty", "args": [{"path": ["uses"]}]}, ENV, "t") == (
            "rel_t_item_uses.targets(id).empty()", ("bool",))
        assert x.calls.call({"call": "count", "args": [{"path": ["uses"]}]}, ENV, "t")[1] == ("int",)

    def test_written_needs_a_step(self, x):
        assert x.calls.call({"call": "written", "args": [{"path": ["note"]}]}, ENV, "t")[0] == 'at(id).keys.count("note") > 0'
        with pytest.raises(ValueError, match="written takes a path to an attribute or a ref"):
            x.calls.call({"call": "written", "args": [{"path": []}]}, ENV, "t")

    def test_base_reads_a_text_or_an_entity_only(self, x):
        assert x.calls.call({"call": "base", "args": [{"path": []}]}, ENV, "t") == ("drift::dd::store::Values::baseOf(at(id).name)", ("text",))
        with pytest.raises(ValueError, match="revision takes a text or an entity"):
            x.calls.call({"call": "revision", "args": [{"lit": 1}]}, ENV, "t")

    def test_stem_and_one_edit_apart_call_the_runtime_values(self, x):
        assert x.calls.call({"call": "stem", "args": [{"path": ["note"]}]}, ENV, "t") == (
            "drift::dd::store::Values::stem(get_t_item_note(id))", ("text",))
        code, kind = x.calls.call({"call": "one-edit-apart", "args": [{"path": ["note"]}, {"lit": "cobol"}]}, ENV, "t")
        assert code == 'drift::dd::store::Values::oneEditApart(get_t_item_note(id), std::string("cobol"))' and kind == ("bool",)
        with pytest.raises(ValueError, match="stem takes a text or an entity"):
            x.calls.call({"call": "stem", "args": [{"lit": 1}]}, ENV, "t")

    def test_no_cycle_adds_its_walk_once(self, x):
        for _ in range(2):
            code, _ = x.calls.call({"call": "no-cycle", "args": [{"path": ["uses"]}]}, ENV, "t")
        assert code == "no_cycle_rel_t_item_uses(id)"
        assert x.members.decls == ["bool no_cycle_rel_t_item_uses(int start) const;"]

    def test_split_and_unique_call_the_runtime_values(self, x):
        said = {"call": "split", "args": [{"path": ["note"]}, {"lit": ","}]}
        assert x.calls.call(said, ENV, "t") == (
            'drift::dd::store::Values::split(get_t_item_note(id), std::string(","))', ("list", "list<text>"))
        assert x.calls.call({"call": "unique", "args": [said]}, ENV, "t")[0].startswith("drift::dd::store::Values::unique(")
        with pytest.raises(ValueError, match="unique takes a list"):
            x.calls.call({"call": "unique", "args": [{"lit": 1}]}, ENV, "t")

    def test_if_is_a_choice_that_runs_only_the_side_taken(self, x):
        assert x.calls.call({"call": "if", "args": [{"lit": True}, {"lit": "a"}, {"path": ["note"]}]}, ENV, "t") == (
            '(true ? std::string("a") : get_t_item_note(id))', ("text",))
        with pytest.raises(ValueError, match="if's two sides differ in type: text and int"):
            x.calls.call({"call": "if", "args": [{"lit": True}, {"lit": "a"}, {"lit": 1}]}, ENV, "t")
        with pytest.raises(ValueError, match="if takes a condition first"):
            x.calls.call({"call": "if", "args": [{"lit": 1}, {"lit": "a"}, {"lit": "b"}]}, ENV, "t")

    def test_members_writes_an_enums_values_in_the_order_declared(self, x):
        assert x.calls.call({"call": "members", "args": [{"path": ["status"]}]}, ENV, "t") == (
            'std::vector<std::string>{std::string("draft"), std::string("approved")}', ("list", "list<text>"))
        with pytest.raises(ValueError, match="members takes the name of an enum of t"):
            x.calls.call({"call": "members", "args": [{"path": ["colour"]}]}, ENV, "t")

