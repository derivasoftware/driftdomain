import re

import pytest

from driftdomain.installed import Installed
from driftdomain.ir.clayer import CLayer
from driftdomain.ir.generator import Generator
from driftdomain.ir.model import Model
from driftdomain.ir.tsface import TsFace

__covers__ = (TsFace,)


class TestTsFace:
    def test_the_face_is_four_files_written_only_when_asked_over_a_c_layer(self, model):
        face = {"typescript/t.js", "typescript/t.d.ts", "typescript/dd_face.js", "typescript/dd_face.d.ts"}
        assert face <= set(Generator(model, "t", c_api="t", typescript=True).files())
        assert not face & set(Generator(model, "t", c_api="t").files())
        with pytest.raises(ValueError, match="over the C layer"):
            Generator(model, "t", typescript=True).files()

    def test_each_number_is_the_c_layers(self, model):
        module, numbers = TsFace(model, "t").module(), CLayer(model, "t").constants()
        assert f'dd.define(Item, {numbers["KIND"]["T_KIND_ITEM"]}, "t:item", {{' in module
        assert f'dd.define(Special, {numbers["KIND"]["T_KIND_SPECIAL"]}, "t:special", {{}});' in module
        assert f'  tags: dd.field({numbers["FIELD"]["T_FIELD_TAGS"]}, dd.list(dd.plain)),' in module
        assert f'  uses: dd.many({numbers["REF"]["T_REF_USES"]}),' in module
        assert f'  usedBy: dd.inverse({numbers["INVERSE"]["T_INVERSE_USED_BY"]}),' in module
        assert 'dd.lists(TStore, "t", [Item, Special]);' in module

    def test_the_shared_module_lists_the_c_layers_statuses_in_order(self):
        text = (Installed().runtime_typescript() / "dd_face.js").read_text(encoding="utf-8")
        listed = re.findall(r'"(\w+)"', re.search(r"const STATUSES = \[(.*?)\]", text)[1])
        assert listed == [name.removeprefix("E_").lower() for name, _, _ in CLayer.STATUSES]

    def test_the_types_give_what_may_be_undefined_and_take_what_goes_back_to_it(self, model):
        types = TsFace(model, "t").types()
        assert 'export declare const Status: readonly ["draft", "approved"];' in types
        assert "export declare class Special extends Item {" in types and "export interface SpecialFields extends ItemFields {}" in types
        for line in ("get status(): Status | undefined;", "set status(value: Status | undefined);", "get tags(): readonly string[] | undefined;",
                     "set tags(value: dd.Items<string> | undefined);", "get uses(): dd.Refs<Item>;", "get usedBy(): readonly Item[];",
                     'get kind(): "t:item" | "t:special";', 'get kind(): "t:special";'):
            assert f"  {line}\n" in types, line
        assert "set usedBy" not in types and "  uses?: dd.Items<Item> | undefined;" in types

    def test_a_ref_to_one_is_the_entity_or_its_name(self, small):
        small["domains"][0]["entities"][0]["refs"][0]["max"] = 1
        face = TsFace(Model(small), "t")
        assert "  uses: dd.one(" in face.module()
        assert "set uses(value: Item | string | undefined);" in face.types()

    def test_a_ref_to_any_kind_or_to_one_not_loaded_is_an_entity(self, model):
        face = TsFace(model, "t")
        assert [face.union(t) for t in ("*", "t:item|t:special", "t:item|other:thing")] == ["dd.Entity", "Item | Special", "dd.Entity"]

    @pytest.mark.parametrize(("name", "member"), [
        ("placed-by", "placedBy"), ("per_unit", "perUnit"), ("a.b", "aB"), ("name", "name_"), ("kind", "kind_"), ("constructor", "constructor_"),
        ("class", "class")])
    def test_a_member_is_its_dd_name_in_camel_case(self, name, member):
        assert TsFace.member(name) == member

    def test_a_ref_named_as_an_attribute_of_its_kind_has_ref_after_it(self, small):
        small["domains"][0]["entities"][0]["attributes"].append({"name": "uses", "type": "bool", "optional": True, "rules": []})
        face = TsFace(Model(small), "t")
        assert "  uses: dd.field(" in face.module() and "  usesRef: dd.many(" in face.module()

    def test_two_members_spelt_alike_are_refused_an_ancestors_too(self, small):
        special = small["domains"][0]["entities"][1]
        special["attributes"] = [{"name": "used.by", "type": "int", "optional": True, "rules": []}]
        with pytest.raises(ValueError, match=r"t:special: used-by of t:item and its own used\.by are both usedBy in the TypeScript face"):
            TsFace(Model(small), "t").files()
        special["attributes"] = [{"name": n, "type": "int", "optional": True, "rules": []} for n in ("per-unit", "per.unit")]
        with pytest.raises(ValueError, match="per-unit and per.unit are both perUnit"):
            TsFace(Model(small), "t").files()

    def test_two_kinds_spelt_alike_are_refused_and_one_named_as_the_store(self, small):
        def renamed(name):
            small["domains"][0]["entities"][1]["name"] = name
            return Model(small)
        for name, other in (("t-store", "the store"), ("item.fields", "t:item"), ("status", "t:status")):
            if name == "status":
                assert "export const StatusValue = " in TsFace(renamed(name), "t").module()  # the enum gives way, as in C++
                continue
            with pytest.raises(ValueError, match=f"{other} and t:{name} are both"):
                TsFace(renamed(name), "t")

    def test_a_kind_of_another_domain_is_named_with_its_domain(self, small):
        small["domains"].append({"name": "u", "enums": [], "traits": [], "checks": [], "entities": [
            {"name": "item", "parent": "t:item", "traits": [], "attributes": [], "refs": [], "rules": []}]})
        assert "export class UItem extends Item {}" in TsFace(Model(small), "t").module()

    def test_the_shared_modules_name_is_no_prefix(self, model):
        with pytest.raises(ValueError, match="give the domain another prefix"):
            TsFace(model, "dd_face")
