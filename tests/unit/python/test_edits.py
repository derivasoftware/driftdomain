import re

import pytest

from driftdomain.ir.edits import Edits
from driftdomain.ir.model import Model
from driftdomain.ir.store import Store

__covers__ = (Edits,)


@pytest.fixture
def code(model) -> str:
    return Store(model, live=True).files()["dd_store.cpp"]


class TestEdits:
    def test_a_store_has_its_editing_members_only_when_a_c_layer_asks_for_them(self, model, code):
        plain = Store(model).files()
        assert "Store::field(" in code and "Store::field(" not in plain["dd_store.cpp"]
        assert "Field field(int id, int key);" in Store(Model(model.doc), live=True).files()["dd_store.hpp"]
        assert "Field field(int id, int key);" not in plain["dd_store.hpp"]

    def test_a_field_is_found_by_the_kind_that_declares_it_with_the_function_load_reads_it_with(self, code):
        assert "      if (const ::t::Item* o = as_t_item(id)) {" in code
        assert re.search(r"FieldOf<::t::Status, ::t::Status, parse_\d+> kType\(\"status\", \{\"draft\", \"approved\"\}\);", code)
        assert "&const_cast<::t::Item*>(o)->status, &kNew.status, true, false};" in code  # a default, not held
        assert "FieldOf<std::optional<std::string>, std::string," in code  # note: optional, no default

    def test_a_ref_is_its_relation_its_target_resolved_as_load_does_and_its_inverse(self, code):
        assert "if (as_t_item(id)) return &rel_t_item_uses;" in code
        assert "return to < 0 ? -1 : ((at(to).kind == 0 || at(to).kind == 1) ? to : -2);" in code
        assert "out = drift::dd::store::Relation::sources_of({&rel_t_item_uses}, id);" in code

    def test_the_kinds_are_listed_with_their_parents_at_their_ids(self, code):
        assert '    {"t:item", -1, false},\n    {"t:special", 0, false},' in code

    def test_the_inverses_are_numbered_by_name_each_with_every_ref_that_has_it(self, small):
        entity = small["domains"][0]["entities"][1]
        entity["refs"] = [{"name": "wants", "target": "item", "min": 0, "max": None, "base": "depends", "inverse": "used-by", "rules": []},
                          {"name": "asks", "target": "item", "min": 0, "max": None, "base": "depends", "inverse": "asked", "rules": []}]
        inverses = Edits.inverses(Model(small))
        assert list(inverses) == ["asked", "used-by"]
        assert [r.name for r in inverses["used-by"]] == ["uses", "wants"]
