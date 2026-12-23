import json
from pathlib import Path

import pytest

from driftdomain.ir.model import Model

__covers__ = (Model,)


class TestModel:
    def test_a_document_that_is_not_dd_ir_0_is_refused(self):
        with pytest.raises(ValueError, match="not a dd-ir/0 document"):
            Model({"ir": "other", "domains": []})

    def test_a_document_without_the_cores_bases_is_refused(self):
        """DS-1203: the bases are the core's, carried by the document; the generator keeps no copy of its own."""
        with pytest.raises(ValueError, match="without the core's bases"):
            Model({"ir": "dd-ir/0", "domains": []})

    def test_a_parent_the_document_names_a_base_is_a_root(self):
        doc = {"ir": "dd-ir/0", "bases": {"entities": ["thing"], "relations": ["relation"]}, "traits": [], "layers": [],
               "domains": [{"name": "t", "entities": [{"name": "a", "parent": "thing"}]}]}
        assert Model(doc).kinds["t:a"].parent is None

    def test_kinds_are_qualified_and_ordered_bases_first(self, model):
        assert [k.qname for k in model.order] == ["t:item", "t:special"]
        assert model.kinds["t:special"].parent == "t:item"

    def test_a_kind_carries_its_ancestors_and_its_traits_attributes(self, model):
        names = [a.name for a in model.attributes(model.kinds["t:special"])]
        assert names == ["owner", "status", "note", "tags"]

    def test_each_member_name_is_numbered_once_in_name_order_and_no_other(self, model):
        """DS-1133: the store's key table, every attribute and ref name any kind declares, by which an instance's present
        and keys hold them."""
        assert model.keys == {"note": 0, "owner": 1, "status": 2, "tags": 3, "uses": 4}
        assert model.key("uses") == 4
        with pytest.raises(ValueError, match="nothing is no attribute or ref"):
            model.key("nothing")

    def test_a_ref_is_found_by_its_name_and_by_its_inverse(self, model):
        assert model.ref("t:special", "uses").target == "t:item"
        assert model.inverse("t:special", "used-by").name == "uses"
        assert model.ref("t:item", "nothing") is None

    def test_the_pattern_nearest_the_kind_holds(self, model):
        assert model.pattern(model.kinds["t:special"]) == "^S-"
        assert model.pattern(model.kinds["t:item"]) is None

    def test_a_rule_without_a_code_is_named_from_its_severity_owner_and_name(self, model):
        assert [r.code for r in model.rules(model.kinds["t:item"])] == ["W-ITEM-NOTED"]

    def test_a_layer_adds_its_ref_to_a_loaded_kind_only(self, small):
        small["layers"] = [{"name": "l", "relations": [
            {"name": "about", "from": {"entity": "t:item"}, "to": {"entity": "t:item", "many": False}, "base": "about"},
            {"name": "lost", "from": {"entity": "x:none"}, "to": {"entity": "t:item"}, "base": "about"}]}]
        m = Model(small)
        about = m.ref("t:item", "about")
        assert (about.layer, about.max) == ("l", 1)

    def test_an_extend_adds_to_a_loaded_entity_lists_a_domain_not_loaded_and_refuses_as_the_engine(self, small):
        # DS-1004: as the engine's IrLoader; the descendant t:special takes the attribute through t:item
        def layer(*extensions):
            doc = dict(small)
            doc["layers"] = [{"name": "l", "relations": [], "extensions": list(extensions)}]
            return doc

        added = {"name": "added", "type": "text", "optional": True, "rules": []}
        m = Model(layer({"entity": "t:item", "attributes": [added]}, {"entity": "far:x", "attributes": [added]},
                        {"entity": "away:y", "attributes": []}, {"entity": "far:z", "attributes": []}))
        assert "added" in [a.name for a in m.attributes(m.kinds["t:special"])]
        assert m.externals == ["far", "away"]
        with pytest.raises(ValueError, match="extend item names no domain"):
            Model(layer({"entity": "item", "attributes": []}))
        with pytest.raises(ValueError, match="extend t:itme names no entity of a domain that is loaded"):
            Model(layer({"entity": "t:itme", "attributes": []}))
        with pytest.raises(ValueError, match="extend t:item declares owner, which t:item already has"):
            Model(layer({"entity": "t:item", "attributes": [dict(added, name="owner")]}))

    def test_a_name_s_domain_prefix_is_read_as_driftcore_splits_it(self):
        # the table the engine's QualifiedNames::split and the runtime's StoreBase::root are held to (DS-1004)
        table = Path(__file__).resolve().parents[2] / "fixtures" / "engine" / "roots.json"
        cases = json.loads(table.read_text(encoding="utf-8"))["roots"]
        assert {n: Model.root(n) for n in cases} == cases

    def test_a_held_attribute_is_carried(self, small):
        first = small["domains"][0]["entities"][0]["attributes"][0]
        first["held"] = True
        m = Model(small)
        assert {a.name: a.held for a in m.attributes(m.kinds["t:item"])}[first["name"]] is True

    def test_one_name_held_with_two_types_is_refused(self, small):
        entities = small["domains"][0]["entities"]
        entities[0]["attributes"].append({"name": "language", "type": "text", "optional": True, "held": True})
        entities[1]["attributes"].append({"name": "language", "type": "int", "optional": True, "held": True})
        with pytest.raises(ValueError, match="language is held as text on t:item and as int on t:special"):
            Model(small)

    def test_a_ref_to_any_kind_keeps_its_star_and_takes_every_kind(self, small):
        small["domains"][0]["entities"][0]["refs"][0]["target"] = "*"
        small["domains"][0]["entities"][0]["refs"][0].pop("inverse")  # a ref to * has none (DS-956)
        m = Model(small)
        assert m.refs(m.kinds["t:item"])[0].target == "*"
        assert [k.qname for k in m.concrete("*")] == [k.qname for k in m.order]

    def test_a_target_takes_each_kind_it_names_and_its_descendants_once_in_the_models_order(self, model):
        assert [k.qname for k in model.concrete("t:item")] == ["t:item", "t:special"]
        assert [k.qname for k in model.concrete("t:special | t:item")] == ["t:item", "t:special"]
        assert [k.qname for k in model.concrete("t:special")] == ["t:special"]
        assert model.concrete("t:nothing") == []
        assert [model.position(k) for k in model.order] == list(range(len(model.order)))

    def test_the_descent_is_walked_once_per_kind_however_many_targets_are_asked(self, model, monkeypatch):
        calls = []
        chain = model.chain
        monkeypatch.setattr(model, "chain", lambda k: calls.append(k.qname) or chain(k))
        for _ in range(3):
            for k in model.order:
                model.concrete(k.qname)
        assert len(calls) == len(model.order)  # DS-1276: a scan per target made the store generator quadratic

    def test_a_kinds_revision_is_its_own_or_inherited(self, small):
        small["domains"][0]["entities"][0]["revision"] = "-\\d+$"
        m = Model(small)
        assert m.revision(m.kinds["t:item"]) == "-\\d+$"
        assert m.revision(m.kinds["t:special"]) == "-\\d+$"  # a kind descending from it carries it too (KindMerger)

    def test_an_abstract_kind_is_kept_as_abstract_and_any_other_is_not(self, small):
        small["domains"][0]["entities"][0]["abstract"] = True
        m = Model(small)
        assert m.kinds["t:item"].abstract and not m.kinds["t:special"].abstract

    def test_a_traits_ref_reaches_each_kind_that_takes_the_trait(self, small):
        trait = small["domains"][0]["traits"][0]
        trait["refs"] = [{"name": "holds", "target": "item", "min": 0, "max": None, "base": "contains", "rules": []}]
        m = Model(small)
        holds = m.ref("t:item", "holds")
        assert (holds.target, holds.base, holds.owner) == ("t:item", "contains", "t:item")
        assert "holds" in [r.name for r in m.refs(m.kinds["t:special"])]  # special descends from item

    def test_an_inverse_on_a_ref_to_any_kind_is_refused_as_the_engine_refuses_it(self, small):
        ref = small["domains"][0]["entities"][0]["refs"][0]
        ref["target"] = "*"  # it keeps its inverse, used-by
        with pytest.raises(ValueError, match=r"^entity t:item: ref uses names any kind, so it has no inverse used-by$"):
            Model(small)

    def test_a_traits_inverse_on_a_ref_to_any_kind_is_refused_naming_the_trait(self, small):
        small["domains"][0]["traits"][0]["refs"] = [
            {"name": "about", "target": "*", "min": 0, "max": None, "base": "traces", "inverse": "concerned-by", "rules": []}]
        with pytest.raises(ValueError, match=r"^trait kept: ref about names any kind, so it has no inverse concerned-by$"):
            Model(small)

    def test_an_ordered_ref_that_does_not_contain_is_refused_as_the_engine_refuses_it(self, small):
        ref = small["domains"][0]["entities"][0]["refs"][0]
        ref["ordered"] = True  # DS-1044: only what a ref holds has a place among its siblings
        with pytest.raises(ValueError, match=r"^entity t:item: ref uses is ordered but does not contain$"):
            Model(small)

    def test_derived_as_a_refs_name_or_base_is_refused_as_the_engine_refuses_it(self, small):
        ref = small["domains"][0]["entities"][0]["refs"][0]
        ref["name"] = "derived"  # DS-1084: derived is a ref's mark
        with pytest.raises(ValueError, match=r"^entity t:item: a ref is named derived, which is a ref's mark$"):
            Model(small)
        ref["name"], ref["base"] = "uses", "derived"
        with pytest.raises(ValueError, match=r"^entity t:item: ref uses has the base derived, which is a ref's mark$"):
            Model(small)

    def test_an_ordered_contains_ref_is_read(self, small):
        small["domains"][0]["traits"][0]["refs"] = [
            {"name": "holds", "target": "item", "min": 0, "max": None, "base": "contains", "ordered": True, "rules": []}]
        assert Model(small).ref("t:item", "holds").base == "contains"

    def test_an_enum_declared_nowhere_is_refused(self, small):
        small["domains"][0]["entities"][0]["attributes"][0]["type"] = {"enum": "missing"}
        with pytest.raises(ValueError, match="enum missing is declared nowhere in t"):
            Model(small)

    def test_a_traits_ref_is_one_ref_per_kind_that_has_it_and_its_inverse_finds_them_all(self):
        import json
        import pathlib

        ir = pathlib.Path(__file__).parents[2] / "fixtures" / "engine" / "trait-refs.ir.json"
        m = Model(json.loads(ir.read_text(encoding="utf-8")))
        owners = [r.owner for r in m.inverses("driftspec:artefacts.requirement", "satisfied-by")]
        assert owners == ["driftspec:structure.class", "driftspec:structure.module", "driftspec:structure.interface",
                          "driftspec:structure.operation"]
        assert m.inverse("driftspec:artefacts.requirement", "satisfied-by").owner == owners[0]

    @staticmethod
    def scanned(m, k):
        """refs_naming as every ref was scanned for each kind before DS-1278: the oracle."""
        chain = {c.qname for c in m.chain(k)}
        return [r for other in m.order for r in other.own_refs
                if r.inverse and r.target != "*" and chain & set(r.target.split("|"))]

    def test_the_refs_naming_a_kind_or_its_bases_by_inverse_are_every_kinds_scan_in_the_models_order(self, model):
        ir = Path(__file__).parents[2] / "fixtures" / "engine" / "trait-refs.ir.json"
        for m in (model, Model(json.loads(ir.read_text(encoding="utf-8")))):
            for k in m.order:
                assert [id(r) for r in m.refs_naming(k)] == [id(r) for r in self.scanned(m, k)], k.qname
        assert [r.name for r in model.refs_naming(model.kinds["t:special"])] == ["uses"]  # named through its base

    def test_the_refs_by_target_are_gathered_once_however_many_kinds_ask(self, model, monkeypatch):
        model.refs_naming(model.kinds["t:item"])  # the first ask gathers them
        monkeypatch.setattr(type(model), "order", property(lambda m: pytest.fail("the refs were walked again")),
                            raising=False)
        for k in model.kinds.values():
            model.refs_naming(k)

    def test_a_type_family_is_read_as_the_type_it_names_at_any_depth(self):
        import json
        import pathlib

        ir = pathlib.Path(__file__).parents[2] / "fixtures" / "engine" / "type-families.ir.json"
        m = Model(json.loads(ir.read_text(encoding="utf-8")))
        assert m.expand("shop", "map<name, count>") == "map<text, int>"
        assert m.expand("shop", "list<name>") == "list<text>"
        assert m.expand("other", "list<name>") == "list<name>"  # a family is its domain's

    def test_type_families_naming_each_other_in_a_circle_are_refused(self, model):
        model.families = {("t", "a"): "list<b>", ("t", "b"): "list<a>"}
        with pytest.raises(ValueError, match="name each other in a circle"):
            model.expand("t", "a")

    def test_an_enum_with_the_cpp_name_of_a_kind_of_its_domain_takes_another(self, small):
        small["domains"][0]["enums"].append({"name": "item", "values": ["a"]})
        m = Model(small)
        assert m.enums[("t", "item")].type_name == "ItemValue" and m.enums[("t", "item")].cpp == "::t::ItemValue"
        assert m.enums[("t", "status")].type_name == "Status"
