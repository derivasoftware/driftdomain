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
        assert f'dd.define(item, {numbers["KIND"]["T_KIND_item"]}, "t:item", {{' in module
        assert f'dd.define(special, {numbers["KIND"]["T_KIND_special"]}, "t:special", {{}});' in module
        assert f'  tags: dd.field({numbers["FIELD"]["T_FIELD_tags"]}, dd.list(dd.plain)),' in module
        assert f'  uses: dd.many({numbers["REF"]["T_REF_uses"]}),' in module
        assert f'  used_by: dd.inverse({numbers["INVERSE"]["T_INVERSE_used_by"]}),' in module
        assert 'dd.lists(TStore, "t", [item, special]);' in module

    def test_the_shared_module_lists_the_c_layers_statuses_in_order(self):
        text = (Installed().runtime_typescript() / "dd_face.js").read_text(encoding="utf-8")
        listed = re.findall(r'"(\w+)"', re.search(r"const STATUSES = \[(.*?)\]", text)[1])
        assert listed == [name.removeprefix("E_").lower() for name, _, _ in CLayer.STATUSES]

    def test_the_types_give_what_may_be_undefined_and_take_what_goes_back_to_it(self, model):
        types = TsFace(model, "t").types()
        assert 'export declare const status: readonly ["draft", "approved"];' in types
        assert "export declare class special extends item {" in types and "export interface specialFields extends itemFields {}" in types
        for line in ("get status(): status | undefined;", "set status(value: status | undefined);", "get tags(): readonly string[] | undefined;",
                     "set tags(value: dd.Items<string> | undefined);", "get uses(): dd.Refs<item>;", "get used_by(): readonly item[];",
                     'get $kind(): "t:item" | "t:special";', 'get $kind(): "t:special";'):
            assert f"  {line}\n" in types, line
        assert "set used_by" not in types and "  uses?: dd.Items<item> | undefined;" in types

    def test_a_ref_to_one_is_the_entity_or_its_name(self, small):
        small["domains"][0]["entities"][0]["refs"][0]["max"] = 1
        face = TsFace(Model(small), "t")
        assert "  uses: dd.one(" in face.module()
        assert "set uses(value: item | string | undefined);" in face.types()

    def test_a_ref_to_any_kind_or_to_one_not_loaded_is_an_entity(self, model):
        face = TsFace(model, "t")
        assert [face.union(t) for t in ("*", "t:item|t:special", "t:item|other:thing")] == ["dd.Entity", "item | special", "dd.Entity"]

    def test_an_attribute_may_be_called_as_what_every_entity_has(self, small):
        small["domains"][0]["entities"][0]["attributes"] += [{"name": n, "type": "text", "optional": True, "rules": []} for n in ("name", "kind", "store")]
        types = TsFace(Model(small), "t").types()
        assert all(f"  get {n}(): string | undefined;\n" in types for n in ("name", "kind", "store")) and "  get $store(): TStore;\n" in types

    @pytest.mark.parametrize(("name", "other"), [("TStore", "the store"), ("itemFields", "t:item")])
    def test_a_kind_named_as_the_store_or_as_a_kinds_fields_is_refused(self, small, name, other):
        small["domains"][0]["entities"][1]["name"] = name
        with pytest.raises(ValueError, match=f"{other} and t:{name} are both"):
            TsFace(Model(small), "t")

    def test_a_traits_enum_is_one_in_two_domains_that_use_the_trait(self, small):
        small["traits"] = [{"name": "marked", "enums": [{"name": "mark", "values": ["cold"]}], "attributes": [
            {"name": "mark", "type": {"enum": "mark"}, "optional": True, "rules": []}], "rules": [], "transitions": []}]
        small["domains"][0]["entities"][0]["traits"] = ["marked"]
        small["domains"].append({"name": "u", "enums": [], "traits": [], "checks": [], "entities": [
            {"name": "box", "parent": "static", "traits": ["marked"], "attributes": [], "refs": [], "rules": []}]})
        assert TsFace(Model(small), "t").module().count("export const mark = ") == 1

    def test_the_shared_modules_name_is_no_prefix(self, model):
        with pytest.raises(ValueError, match="give the domain another prefix"):
            TsFace(model, "dd_face")
