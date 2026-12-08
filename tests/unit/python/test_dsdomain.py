from driftdomain.ir.dsdomain import DsDomain

__covers__ = (DsDomain,)


class TestDsDomain:
    def test_an_entity_is_the_kind_its_last_segment_names(self, ds_domain):
        assert ds_domain.kind("artefacts.verification") == "Verification"
        assert ds_domain.kind("common.artefact") is None

    def test_its_members_are_its_ancestors_then_its_traits_then_its_own(self, ds_domain):
        names = [a["name"] for a in ds_domain.members("artefacts.verification", "attributes")]
        assert names == ["title", "status", "method", "tests", "escape"]
        assert [a["name"] for a in ds_domain.members("artefacts.requirement", "attributes", own=True)] == ["extension"]

    def test_an_inverse_names_the_ref_that_reaches_the_entity(self, ds_domain):
        assert ds_domain.inverse("artefacts.requirement", "verified-by")["name"] == "verifies"
        assert ds_domain.inverse("artefacts.verification", "verified-by") is None

    def test_its_holders_are_the_kinds_that_contain_it_in_identity_order(self, ds_domain):
        assert ds_domain.holders("artefacts.verification") == ["Package", "Requirement"]
        ds_domain.parents_order["Verification"] = ["Requirement", "Package"]
        assert ds_domain.holders("artefacts.verification") == ["Requirement", "Package"]

    def test_a_modules_entities_are_its_ds_kinds_in_identity_order(self, ds_domain):
        assert ds_domain.module_entities("artefacts") == ["artefacts.requirement", "artefacts.verification"]
