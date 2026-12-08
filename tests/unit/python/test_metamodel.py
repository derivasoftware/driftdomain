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
