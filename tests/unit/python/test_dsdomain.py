from driftdomain.ir.dsdomain import DsDomain

__covers__ = (DsDomain,)


class TestDsDomain:
    def test_an_entity_is_the_kind_its_last_segment_names(self, ds_domain):
        assert ds_domain.kind("artefacts.verification") == "Verification"
        assert ds_domain.kind("common.structure") is None

    def test_its_members_are_its_ancestors_then_its_traits_then_its_own(self, ds_domain):
        names = [a["name"] for a in ds_domain.members("artefacts.verification", "attributes")]
        assert names == ["title", "status", "method", "tests", "escape"]
        # own: what it declares itself and through its traits (the lifecycle's here, DS-1203), not its ancestors'
        assert [a["name"] for a in ds_domain.members("artefacts.requirement", "attributes", own=True)] == ["title", "status", "extension"]
        assert ds_domain.carries("artefacts.requirement", "common.lifecycle")
        assert not ds_domain.carries("structure.package", "common.lifecycle")

    def test_an_inverse_names_the_ref_that_reaches_the_entity(self, ds_domain):
        assert ds_domain.inverse("artefacts.requirement", "verified-by")["name"] == "verifies"
        assert ds_domain.inverse("artefacts.verification", "verified-by") is None

    def test_its_holders_are_the_kinds_that_contain_it_in_identity_order(self, ds_domain):
        assert ds_domain.holders("artefacts.verification") == ["Package", "Requirement"]
        ds_domain.parents_order["Verification"] = ["Requirement", "Package"]
        assert ds_domain.holders("artefacts.verification") == ["Requirement", "Package"]

    def test_a_modules_entities_are_its_ds_kinds_in_identity_order(self, ds_domain):
        assert ds_domain.module_entities("artefacts") == ["artefacts.requirement", "artefacts.verification"]


class TestDsDomainKinds:
    def test_a_kind_is_its_own_and_a_base_every_kind_descending_from_it_in_identity_order(self, ds_domain):
        """DS-1032: the kinds a check is asked of; with a module, only that module's."""
        assert ds_domain.kinds("artefacts.verification") == ["Verification"]
        assert ds_domain.kinds("common.structure") == ["Package"]
        assert ds_domain.kinds("common.structure", "structure") == ["Package"]
        assert ds_domain.kinds("common.structure", "artefacts") == []
        assert ds_domain.kinds("structure.package", "artefacts") == []

    def test_it_reads_the_mappings_table_fields_and_families_and_each_is_empty_when_absent(self):
        from driftdomain.ir.dsdomain import DsDomain

        from conftest import DS_SMALL

        mapping = {"identity": ["Package"], "table": ["Package"], "fields": {"Package": ["title"]}, "families": {"exit": "exit *"}}
        d = DsDomain(DS_SMALL, mapping)
        assert (d.table, d.fields_order, d.families) == (["Package"], {"Package": ["title"]}, {"exit": "exit *"})
        bare = DsDomain(DS_SMALL, {"identity": ["Package"]})
        assert (bare.table, bare.fields_order, bare.families) == ([], {}, {})
