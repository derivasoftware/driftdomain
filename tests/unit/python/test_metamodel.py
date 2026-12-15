import pytest

from driftdomain.ir.metamodel import MetamodelTables

__covers__ = (MetamodelTables,)


class TestMetamodelTables:
    def test_an_enum_is_a_closed_field_and_status_its_own_type(self, ds_domain):
        t = MetamodelTables(ds_domain)
        status = ds_domain.member("artefacts.verification", "attributes", "status")
        method = ds_domain.member("artefacts.verification", "attributes", "method")
        assert t.field(status) == 'closed("status", FieldType::Status, "draft or approved", {"draft", "approved"})'
        assert t.field(method) == 'closed("method", FieldType::Name, "test or review", {"test", "review"})'

    def test_a_map_is_a_family_and_its_source_picks_the_builder(self, ds_domain):
        escape = ds_domain.member("artefacts.verification", "attributes", "escape")
        assert MetamodelTables(ds_domain).field(escape) == 'derived("escape.*", FieldType::Text, "how it escapes")'

    @pytest.mark.parametrize("type_, ftype", [("number", "Number"), ("patterns", "Patterns"), ("records", "Records")])
    def test_the_domains_number_patterns_and_records_are_ds_field_types(self, ds_domain, type_, ftype):
        a = {"name": "x", "type": type_, "meaning": "m"}
        assert MetamodelTables(ds_domain).field(a) == f'writtenField("x", FieldType::{ftype}, "m")'

    def test_a_set_of_an_enum_is_names_closed_over_its_values_when_written(self, ds_domain):
        t = MetamodelTables(ds_domain)
        a = {"name": "x", "type": "set<artefacts.method>", "meaning": "m"}
        assert t.field(a) == 'closed("x", FieldType::Names, "m", {"test", "review"})'
        assert t.field(dict(a, source="derived")) == 'derived("x", FieldType::Names, "m")'  # ds sets it: not closed

    def test_a_set_of_no_enum_is_refused(self, ds_domain):
        with pytest.raises(ValueError, match="ds has no field type for x: set<nothing>"):
            MetamodelTables(ds_domain).field({"name": "x", "type": "set<nothing>"})

    def test_another_module_appends_its_own_kinds_and_leaves_artefact_to_artefacts(self, ds_domain):
        text = MetamodelTables(ds_domain).source("views")
        assert "void Metamodel::appendViews(std::vector<KindSpec>& k) {" in text
        assert "Metamodel::artefact()" not in text  # one definition, however many modules ds links

    def test_a_type_ds_has_no_field_for_is_refused(self, ds_domain):
        with pytest.raises(ValueError, match="ds has no field type for x: date"):
            MetamodelTables(ds_domain).field({"name": "x", "type": "date"})

    def test_an_artefact_kind_adds_its_own_fields_to_the_artefacts_and_a_bool_is_a_flag(self, ds_domain):
        ds_domain.parents_order["Requirement"] = ["Package", "Requirement"]  # the mapping's literal list
        row = MetamodelTables(ds_domain).kind_row("artefacts.requirement")
        assert row == ('  k.push_back({Kind::Requirement, "what it promises", plus(artefact(), {}), {"extension"}, '
                       "{Kind::Package, Kind::Requirement}});")

    def test_the_source_defines_artefact_and_appends_the_modules_kinds(self, ds_domain):
        text = MetamodelTables(ds_domain).source("artefacts")
        assert 'std::vector<FieldSpec> Metamodel::artefact() { return {writtenField("title", FieldType::Text, "one sentence"), ' in text
        assert text.index("Kind::Requirement,") < text.index("Kind::Verification,")
        assert "void Metamodel::appendArtefacts(std::vector<KindSpec>& k) {" in text

    # DS-1189: ds's whole table of kinds, as ds's own Metamodel.cpp writes it
    def test_a_kind_the_domain_marks_top_is_a_top_row(self, ds_domain):
        ds_domain.entities["structure.package"]["top"] = True
        assert MetamodelTables(ds_domain).kind_row("structure.package").endswith(", true});")
        assert not MetamodelTables(ds_domain).kind_row("artefacts.requirement").endswith(", true});")

    def test_a_family_takes_the_key_the_mappings_families_give_it(self, ds_domain):
        ds_domain.families["escape"] = "escape *"
        escape = ds_domain.member("artefacts.verification", "attributes", "escape")
        assert MetamodelTables(ds_domain).field(escape) == 'derived("escape *", FieldType::Text, "how it escapes")'

    def test_a_field_the_domain_marks_identity_holds_one(self, ds_domain):
        a = {"name": "x", "type": "name", "source": "derived", "identity": True, "meaning": "m"}
        assert MetamodelTables(ds_domain).field(a) == 'holdingIdentity(derived("x", FieldType::Name, "m"))'

    def test_the_written_name_is_no_field(self, ds_domain):
        ds_domain.written_name["Verification"] = "method"
        assert '"method"' not in MetamodelTables(ds_domain).fields_of("artefacts.verification")

    def test_the_mapping_orders_a_kinds_fields_and_refuses_an_order_of_other_fields(self, ds_domain):
        t = MetamodelTables(ds_domain)
        ds_domain.fields_order["Verification"] = ["escape", "tests", "method"]
        fields = t.fields_of("artefacts.verification")
        assert fields.index('"escape.*"') < fields.index('"tests"') < fields.index('"method"')
        ds_domain.fields_order["Verification"] = ["tests"]
        with pytest.raises(ValueError, match="the mapping orders Verification's fields"):
            t.fields_of("artefacts.verification")

    def test_every_kind_is_appended_once_in_the_tables_order_with_artefact_defined(self, ds_domain):
        ds_domain.table[:] = ["Verification", "Package", "Requirement"]
        text = MetamodelTables(ds_domain).kinds_source()
        assert "void Metamodel::appendKinds(std::vector<KindSpec>& k) {" in text
        assert text.count("std::vector<FieldSpec> Metamodel::artefact()") == 1
        assert text.index("Kind::Verification,") < text.index("Kind::Package,") < text.index("Kind::Requirement,")

    @pytest.mark.parametrize("table", [[], ["Package", "Requirement"], ["Package", "Requirement", "Verification", "Step"]])
    def test_a_table_that_is_not_the_domains_kinds_is_refused(self, ds_domain, table):
        ds_domain.table[:] = table
        with pytest.raises(ValueError, match="the mapping's table and the domain's kinds differ"):
            MetamodelTables(ds_domain).kinds_source()
