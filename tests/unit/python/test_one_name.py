import pytest

from driftdomain.ir.generator import Generator
from driftdomain.ir.model import Model
from driftdomain.ir.one_name import OneName

__covers__ = (OneName,)


def field(name):
    return {"name": name, "type": "int", "optional": True, "rules": []}


def refused(document) -> list[str]:
    with pytest.raises(ValueError) as why:
        OneName.check(Model(document))
    return str(why.value).split("\n")


class TestOneName:
    def test_the_generator_refuses_before_it_writes(self, small, tmp_path):
        small["domains"][0]["enums"].append({"name": "Item", "values": ["a"]})
        with pytest.raises(ValueError, match="one-name: enum Item and entity item are Item and item, too alike, in the generated code; rename one"):
            Generator(Model(small), "t").write(tmp_path / "out")
        assert not (tmp_path / "out").exists()

    def test_an_entity_of_another_domain_or_module_meets_it(self, small):
        small["domains"].append({"name": "u", "enums": [], "traits": [], "checks": [], "entities": [
            {"name": "stock.item", "parent": "static", "traits": [], "attributes": [], "refs": [], "rules": []}]})
        assert refused(small) == ["one-name: entity u:stock.item and entity t:item are both item in the generated code; rename one"]

    def test_the_members_of_an_entity_meet_inherited_ones_too(self, small):
        special = small["domains"][0]["entities"][1]
        special["attributes"] = [field("used_by"), field("uses"), field("per-unit"), field("per_unit")]
        assert refused(small) == ["one-name: attribute per_unit and attribute per-unit are both per_unit in the generated code; rename one",
                                  "one-name: ref uses and attribute uses of entity special are both uses in the generated code; rename one",
                                  "one-name: inverse used-by and attribute used_by of entity special are both used_by in the generated code; rename one"]

    def test_the_values_of_an_enum_meet(self, small):
        small["domains"][0]["enums"][0]["values"] = ["draft", "on-hold", "on_hold"]
        assert refused(small) == ["one-name: value on_hold and value on-hold of enum status are both on_hold in the generated code; rename one"]

    def test_a_kept_word_a_shared_inverse_and_a_member_named_as_its_type_do_not(self, small):
        item, special = small["domains"][0]["entities"]
        item["attributes"].append(field("class"))
        special["refs"] = [{"name": "wants", "target": "item", "min": 0, "max": None, "base": "depends", "inverse": "used-by", "rules": []}]
        OneName.check(Model(small))
