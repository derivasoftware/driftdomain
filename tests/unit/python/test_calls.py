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


class TestCallsJoin:
    def test_join_puts_the_separator_between_a_lists_texts_or_a_refs_names(self, model):
        x = Expressions(model, Members(model))
        env = {"v": ("v_v", "t:item"), "": ("v_v", "t:item")}
        code, typ = x.calls.call({"call": "join", "args": [{"path": ["v", "tags"]}, {"lit": "/"}]}, env, "t")
        assert (code, typ) == ('drift::dd::store::Values::join(get_t_item_tags(v_v), std::string("/"))', ("text",))
        code, _ = x.calls.call({"call": "join", "args": [{"path": ["v", "uses"]}, {"lit": " + "}]}, env, "t")
        assert "for (int t_ : rel_t_item_uses.targets(v_v))" in code and "at(t_).name" in code
        with pytest.raises(ValueError, match="join takes a ref's instances or a list of texts, not a text"):
            x.calls.call({"call": "join", "args": [{"path": ["v", "note"]}, {"lit": ","}]}, env, "t")
