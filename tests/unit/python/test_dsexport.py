import json

import pytest

from driftdomain.ir.dsexport import DsExport

__covers__ = (DsExport,)


def loc(line):
    return {"file": "./w.ds", "line": line, "column": 1}


EXPORT = {
    "version": "0.3.44",
    "entities": [
        {"id": "shop", "kind": "package", "fields": {"language": "go"}, "flags": [], "location": loc(1)},
        {"id": "shop@store", "kind": "module", "fields": {"language": "go"}, "flags": [], "location": loc(2)},
        {"id": "shop@store::Point", "kind": "class", "fields": {}, "flags": ["dataclass"], "location": loc(3)},
        {"id": "shop@store::Point::norm", "name": "norm", "kind": "method", "fields": {"params": "a: int, b: int"}, "flags": ["abstract"],
         "location": loc(4)},
        {"id": "shop@store::Desk::sell::sequence::m0", "kind": "message", "fields": {"argc": "2"}, "flags": [],
         "location": loc(5)},
        {"id": "diagram:WALK::1", "kind": "step", "name": "Only", "fields": {"text": "t"}, "flags": [], "location": loc(6)},
        {"id": "diagram:WALK", "kind": "diagram", "fields": {"kind": "walkthrough"}, "flags": [], "location": loc(7)},
    ],
    "relations": [
        {"kind": "contains", "from": "shop", "to": "shop@store"},
        {"kind": "contains", "from": "shop@store", "to": "shop@store::Point"},
        {"kind": "contains", "from": "shop@store::Point", "to": "shop@store::Point::norm"},
        {"kind": "contains", "from": "diagram:WALK", "to": "diagram:WALK::1"},
        {"kind": "calls", "from": "shop@store::Desk::sell::sequence::m0", "to": "shop@store::Point::norm",
         "location": loc(5)},
        {"kind": "about", "from": "shop@store::Point", "to": "shop"},
    ],
    "findings": [{"code": "W-X", "subject": "shop@store::Point", "message": "m", "location": loc(3)}],
    "coverage": [],
}


class TestDsExport:
    def test_a_name_leaves_out_the_package_and_a_declared_module_and_joins_members_by_dots(self):
        x = DsExport(EXPORT, "w.ds")
        assert x.name("shop@store::Point::norm") == "Point.norm"
        assert x.name("shop@store::Desk::sell::sequence::m0") == "Desk.sell.m0"
        assert x.name("diagram:WALK::1") == "WALK.1"
        assert x.name("shop@other::Thing") == "other.Thing"  # no module of that name: kept
        assert list(x.names())[0] == "shop@store::Desk::sell::sequence::m0"  # the longest first

    def test_an_entity_is_an_instance_of_the_domains_kind_its_fields_flags_and_relations_as_written(self):
        doc = DsExport(EXPORT, "w.ds", named={"step": "label"}).instances("w")
        by = {i["name"]: i for i in doc["instances"]}
        assert by["Point"]["kind"] == "driftspec:structure.class"
        assert by["Point"]["attributes"] == {"dataclass": True}
        assert by["Point"]["refs"] == {"methods": ["Point.norm"]}  # contains, by the kinds it joins; about is none
        assert by["Point.norm"]["attributes"] == {"params": [{"name": "a", "type": "int"}, {"name": "b", "type": "int"}],
                                                  "abstract": True}
        assert by["Desk.sell.m0"]["attributes"] == {"argc": 2}
        assert by["Desk.sell.m0"]["refs"] == {"calls": ["Point.norm"]}
        assert by["WALK"]["refs"] == {"steps": ["WALK.1"]}
        assert by["WALK.1"]["attributes"] == {"text": "t", "label": "Only"}  # its written name (DS-1047)
        assert by["Point"]["location"] == {"file": "w.ds", "line": 3}

    def test_a_state_and_its_views_are_instances_and_a_ref_names_each_target_once(self):
        """DS-1119: a state machine and its views, its final states split, its subject once though ds relates it once
        for each place that names it."""
        export = {
            "version": "0.3.88",
            "entities": [
                {"id": "shop@store", "kind": "module", "fields": {}, "flags": [], "location": loc(1)},
                {"id": "shop@store::Cart", "kind": "class", "fields": {}, "flags": [], "location": loc(2)},
                {"id": "shop@store::Cart::state", "kind": "state",
                 "fields": {"initial": "Open", "final": "Shipped, Cancelled"}, "flags": [], "location": loc(3)},
                {"id": "shop@store::Cart::state::Open", "kind": "view", "fields": {"text": "t"}, "flags": [],
                 "location": loc(4)},
            ],
            "relations": [
                {"kind": "contains", "from": "shop@store", "to": "shop@store::Cart"},
                {"kind": "behaviour-of", "from": "shop@store::Cart::state", "to": "shop@store::Cart",
                 "location": loc(3)},
                {"kind": "behaviour-of", "from": "shop@store::Cart::state", "to": "shop@store::Cart",
                 "location": loc(5)},
                {"kind": "contains", "from": "shop@store::Cart::state", "to": "shop@store::Cart::state::Open"},
            ],
            "findings": [],
            "coverage": [],
        }
        by = {i["name"]: i for i in DsExport(export, "w.ds").instances("w")["instances"]}
        assert by["Cart.state"]["kind"] == "driftspec:logic.state"
        assert by["Cart.state"]["attributes"] == {"initial": "Open", "final": ["Shipped", "Cancelled"]}
        assert by["Cart.state"]["refs"] == {"behaviour-of": ["Cart"]}
        assert by["Cart.state"]["ref_locations"] == {"behaviour-of": {"Cart": {"file": "w.ds", "line": 3}}}
        assert by["Cart.state.Open"]["kind"] == "driftspec:behaviour.view"

    def test_a_class_holds_its_attributes_and_a_module_its_variables_as_the_domains_refs(self):
        """DS-1117: contains from a class or a module to an attribute is its attributes ref (ds's REQ-00981-1)."""
        export = {
            "version": "0.3.88",
            "entities": [
                {"id": "shop", "kind": "package", "fields": {}, "flags": [], "location": loc(1)},
                {"id": "shop@till", "kind": "module", "fields": {}, "flags": [], "location": loc(2)},
                {"id": "shop@till::limit", "kind": "attribute", "fields": {"type": "int"}, "flags": [],
                 "location": loc(3)},
                {"id": "shop@till::Drawer", "kind": "class", "fields": {}, "flags": [], "location": loc(4)},
                {"id": "shop@till::Drawer::cash", "kind": "attribute", "fields": {}, "flags": [], "location": loc(5)},
            ],
            "relations": [
                {"kind": "contains", "from": "shop", "to": "shop@till"},
                {"kind": "contains", "from": "shop@till", "to": "shop@till::limit", "location": loc(3)},
                {"kind": "contains", "from": "shop@till", "to": "shop@till::Drawer"},
                {"kind": "contains", "from": "shop@till::Drawer", "to": "shop@till::Drawer::cash", "location": loc(5)},
            ],
            "findings": [],
            "coverage": [],
        }
        by = {i["name"]: i for i in DsExport(export, "w.ds").instances("w")["instances"]}
        assert by["till"]["refs"] == {"attributes": ["limit"]}  # its classes stay out, as before
        assert by["till"]["ref_locations"] == {"attributes": {"limit": {"file": "w.ds", "line": 3}}}
        assert by["Drawer"]["refs"] == {"attributes": ["Drawer.cash"]}
        assert by["limit"]["kind"] == "driftspec:structure.members.attribute"

    def test_a_ref_is_located_where_ds_writes_its_relation(self):
        """DS-1048: ref_locations, {ref: {target: {file, line}}}, from each relation the export locates; none else."""
        by = {i["name"]: i for i in DsExport(EXPORT, "w.ds").instances("w")["instances"]}
        assert by["Desk.sell.m0"]["ref_locations"] == {"calls": {"Point.norm": {"file": "w.ds", "line": 5}}}
        assert "ref_locations" not in by["Point"]  # its contains has no location

    def test_a_written_name_is_the_mappings_written_name(self):
        """DS-1048: the attribute that holds a kind's written name is the generator mapping's, said once."""
        assert DsExport.named_of({"written_name": {"Step": "label"}}) == {"step": "label"}
        by = {i["name"]: i for i in DsExport(EXPORT, "w.ds").instances("w")["instances"]}
        assert by["WALK.1"]["attributes"] == {"text": "t"}  # named by none: not held

    def test_a_language_held_from_the_container_is_not_written_and_written_puts_back_what_the_export_leaves_out(self):
        b = {"default": "0", "name": "b", "type": "int"}
        doc = DsExport(EXPORT, "w.ds", {"Point.norm": {"params": [{"name": "a", "type": "int"}, b]}}).instances("w")
        by = {i["name"]: i for i in doc["instances"]}
        assert by["shop"]["attributes"] == {"language": "go"}
        assert by["store"]["attributes"] == {}
        assert by["Point.norm"]["attributes"]["params"][1] == b

    def test_params_are_the_exports_records_when_it_writes_them_else_the_texts_parts_with_no_default(self):
        """REQ-01429-1: ds's param_records as they are (DS-1053); an older export's text, each part a name and a type."""
        records = [{"name": "a", "type": "int"}, {"default": "0", "name": "b", "type": "int"}]
        assert DsExport.parameters({"params": "a: int, b: int", "param_records": records}) == records
        assert DsExport.parameters({"params": "a: int, T"}) == [{"name": "a", "type": "int"}, {"name": "T"}]
        assert DsExport.parameters({"params": ""}) == []
        assert DsExport.parameters({"params": "m: map<text, text>, f: fn(a, b)"}) == [
            {"name": "m", "type": "map<text, text>"}, {"name": "f", "type": "fn(a, b)"}]  # commas inside brackets stay
        assert DsExport.top_level("f: fn(a) -> int, g: map<k, fn() -> v>, n: int") == [
            "f: fn(a) -> int", " g: map<k, fn() -> v>", " n: int"]  # the > of -> closes nothing
        doc = DsExport(dict(EXPORT, entities=[dict(EXPORT["entities"][3], fields={"params": "a: int, b: int", "param_records": records})]),
                       "w.ds").instances("w")
        assert doc["instances"][0]["attributes"] == {"params": records, "abstract": True}  # no param_records of its own

    def test_the_record_keeps_each_findings_code_subject_message_and_line(self):
        rec = DsExport(EXPORT, "w.ds", revision="driftspec abc").record()
        assert rec["about"].startswith("ds check of w.ds, recorded with ds 0.3.44 (driftspec abc):")
        assert rec["findings"] == [{"code": "W-X", "subject": "shop@store::Point", "message": "m", "line": 3}]

    def test_ids_that_share_a_short_name_are_named_in_full_and_the_others_keep_theirs(self):
        """REQ-01491-1: two packages' modules of one name, as driftcore and driftspec hold them (DS-1045)."""
        twice = dict(EXPORT, entities=EXPORT["entities"] + [
            {"id": "other@store::Point", "kind": "class", "fields": {}, "flags": [], "location": loc(9)},
            {"id": "other@store", "kind": "module", "fields": {}, "flags": [], "location": loc(8)}])
        x = DsExport(twice, "w.ds")
        assert x.short("other@store::Point") == x.short("shop@store::Point") == "Point"
        assert x.shared() == {"shop@store::Point", "other@store::Point", "shop@store", "other@store"}  # the modules too
        assert x.name("shop@store::Point") == "shop.store.Point"
        assert x.name("other@store::Point") == "other.store.Point"
        assert x.name("shop@store::Point::norm") == "Point.norm"  # no other id is named so: short
        assert len(set(x.names().values())) == len(x.kinds)

    def test_a_method_under_a_holder_named_in_full_keeps_its_own_name_as_its_label(self, driftspec):
        """DS-1062: the mapping's written_name says a method's label, its own name, ds's Entity::name: two packages'
        Point::norm, the other's under a module the export does not declare, so dotted past its holder: each is labelled
        norm."""
        named = DsExport.named_of(json.loads((driftspec / "mappings" / "driftspec.json").read_text(encoding="utf-8")))
        assert named["method"] == "label" and named["step"] == "label"
        norm = {"id": "shop@store::Point::norm", "name": "norm", "kind": "method", "fields": {}, "flags": ["abstract"],
                "location": loc(4)}
        twice = dict(EXPORT, entities=[e if e["id"] != norm["id"] else norm for e in EXPORT["entities"]] + [
            {"id": "other@store::Point", "kind": "class", "fields": {}, "flags": ["dataclass"], "location": loc(9)},
            {"id": "other@store::Point::norm", "name": "norm", "kind": "method", "fields": {}, "flags": ["abstract"],
             "location": loc(10)}])
        by = {i["name"]: i for i in DsExport(twice, "w.ds", named=named).instances("w")["instances"]}
        assert by["Point.norm"]["attributes"]["label"] == "norm"
        assert by["store.Point.norm"]["attributes"]["label"] == "norm"  # other@store, a module it does not declare

    def test_a_field_the_domain_types_a_list_or_a_set_is_split_and_a_visibility_is_named(self):
        """REQ-01492-1: ds writes them as one text and a sign; the domain types them (DS-1045)."""
        x = DsExport(EXPORT, "w.ds")
        assert x.listed("message", "args", "a, f(b, c)") == ["a", "f(b, c)"]  # commas inside brackets are no parts
        assert x.listed("message", "args", "") == []
        assert x.listed("class", "stereotypes", "value") == ["value"]
        assert x.listed("message", "fails", "Oops") == "Oops"  # a message's fails is one name
        assert x.listed("class", "visibility", "+") == "public"
        assert x.listed("method", "visibility", "-") == "private"
        assert x.listed("class", "note", "a, b") == "a, b"

    def test_a_sequence_is_the_behaviour_of_its_subject(self):
        """REQ-01492-1: behaviour-of, as the domain's sequence holds it (DS-1045)."""
        seq = dict(EXPORT, entities=EXPORT["entities"] + [
            {"id": "shop@store::Point::norm::sequence", "kind": "sequence", "fields": {}, "flags": [], "location": loc(9)}],
            relations=EXPORT["relations"] + [
            {"kind": "behaviour-of", "from": "shop@store::Point::norm::sequence", "to": "shop@store::Point::norm"}])
        by = {i["name"]: i for i in DsExport(seq, "w.ds").instances("w")["instances"]}
        assert by["Point.norm.sequence"]["refs"] == {"behaviour-of": ["Point.norm"]}

    def test_the_instance_document_is_written_one_compact_instance_a_line(self):
        """REQ-01331-1: the same document, each instance compact on its own line, none at all on the header's (DS-1168)."""
        doc = {"ir": "dd-ir/0", "workspace": "w", "instances": [{"kind": "k", "name": "ñ", "attributes": {"a": [1, 2]}}, {"name": "b"}]}
        text = DsExport.compact(doc)
        assert text == '{"ir":"dd-ir/0","workspace":"w","instances":[\n{"kind":"k","name":"ñ","attributes":{"a":[1,2]}},\n{"name":"b"}\n]}\n'
        assert json.loads(text) == doc
        empty = {"ir": "dd-ir/0", "workspace": "w", "instances": []}
        assert DsExport.compact(empty) == '{"ir":"dd-ir/0","workspace":"w","instances":[]}\n'

    def test_main_writes_the_three_files_under_out(self, tmp_path, driftspec):
        export = tmp_path / "e.json"
        export.write_text(json.dumps(EXPORT), encoding="utf-8")
        mapping = str(driftspec / "mappings" / "driftspec.json")
        assert DsExport.main([str(export), "--out", str(tmp_path), "--stem", "w", "--mapping", mapping]) == 0
        assert sorted(p.name for p in tmp_path.glob("w.*.json")) == ["w.ds.json", "w.instances.json", "w.names.json"]
        by = {i["name"]: i for i in json.loads((tmp_path / "w.instances.json").read_text(encoding="utf-8"))["instances"]}
        assert by["WALK.1"]["attributes"]["label"] == "Only"  # driftspec's mapping (DS-1048, DS-1190)

    def test_main_takes_the_mapping_it_is_given_and_refuses_without_one(self, tmp_path, capsys):
        """DS-1048, DS-1190: the mapping is the tool's own (driftspec's mappings/driftspec.json), named on the command
        line; driftdomain ships none, so main without --mapping is a usage error."""
        mapping = tmp_path / "m.json"
        mapping.write_text(json.dumps({"written_name": {"Step": "title"}}), encoding="utf-8")
        export = tmp_path / "e.json"
        export.write_text(json.dumps(EXPORT), encoding="utf-8")
        assert DsExport.main([str(export), "--out", str(tmp_path), "--stem", "w", "--mapping", str(mapping)]) == 0
        by = {i["name"]: i for i in json.loads((tmp_path / "w.instances.json").read_text(encoding="utf-8"))["instances"]}
        assert by["WALK.1"]["attributes"] == {"text": "t", "title": "Only"}
        with pytest.raises(SystemExit) as refused:
            DsExport.main([str(export), "--out", str(tmp_path), "--stem", "w"])
        assert refused.value.code == 2 and "--mapping" in capsys.readouterr().err
