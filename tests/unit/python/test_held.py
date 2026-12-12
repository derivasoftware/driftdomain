import pytest

from driftdomain.ir.held import Held
from driftdomain.ir.members import Members
from driftdomain.ir.model import Model

__covers__ = (Held,)


@pytest.fixture
def held_model(small):
    """The small IR with item's note held and its uses ref containment: an item holds the items it uses."""
    item = small["domains"][0]["entities"][0]
    next(a for a in item["attributes"] if a["name"] == "note")["held"] = True
    item["refs"][0]["base"] = "contains"
    return Model(small)


def held(model: Model) -> Held:
    return Held(model, Members(model))


class TestHeld:
    def test_nothing_held_writes_no_member(self, model):
        assert held(model).attributes() == []
        assert held(model).code() == ([], [])

    def test_a_held_attribute_is_found_once_with_the_kinds_that_give_and_take_it(self, held_model):
        h = held(held_model)
        assert [a.name for a in h.attributes()] == ["note"]
        note = h.attributes()[0]
        assert [k.qname for k, _ in h.declaring(note)] == ["t:item", "t:special"]  # special inherits it
        assert [k.qname for k in h.holding(note)] == ["t:item", "t:special"]

    def test_hold_finds_each_holder_once_the_first_loaded_when_several(self, held_model):
        bodies, decls = held(held_model).code()
        assert decls == ["void hold();", "void hold_note(const std::vector<int>& container);"]
        hold = bodies[0]
        assert "for (const auto& [from, to] : rel_t_item_uses.rows) if (container[to] < 0 || from < container[to]) container[to] = from;" in hold
        assert "hold_note(container);" in hold

    def test_a_held_value_goes_into_its_field_and_present_never_into_keys(self, held_model):
        h = held(held_model)
        body, decl = h.attribute(h.attributes()[0])
        assert decl == "void hold_note(const std::vector<int>& container);"
        assert 'instances[static_cast<std::size_t>(id)].present.insert(0 /* note */);' in body
        assert "keys.insert" not in body
        assert "case 0: t_t_item[at(id).index].note = v; break;" in body and "case 1: t_t_special[at(id).index].note = v; break;" in body

    def test_the_walk_settles_each_instance_once_and_stops_at_a_cycle(self, held_model):
        h = held(held_model)
        body, _ = h.attribute(h.attributes()[0])
        assert "std::vector<int> settled(instances.size(), kUnsettled);" in body
        assert "if (known == kAsking) break;  // a cycle: nothing written above it holds" in body
        assert "for (const int p : path) settled[static_cast<std::size_t>(p)] = found;" in body

    def test_a_containment_ref_a_trait_gives_is_walked(self, small):
        # driftspec's box trait gives package its modules ref: hold() must read that table too
        item = small["domains"][0]["entities"][0]
        next(a for a in item["attributes"] if a["name"] == "note")["held"] = True
        small["domains"][0]["traits"][0]["refs"] = [
            {"name": "holds", "target": "item", "min": 0, "max": None, "base": "contains", "rules": []}]
        bodies, _ = held(Model(small)).code()
        assert "for (const auto& [from, to] : rel_t_item_holds.rows)" in bodies[0]
