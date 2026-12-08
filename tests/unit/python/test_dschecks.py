import pytest

from driftdomain.ir.dschecks import DsChecks

__covers__ = (DsChecks,)


class TestDsChecks:
    def test_a_code_is_a_member_by_its_words_after_the_severity(self):
        assert DsChecks.member("W-REQ-NO-VERIFICATION") == "reqNoVerification"

    def test_a_member_walks_its_kind_and_reports_what_breaks_with_the_metamodels_finding(self, ds_domain):
        text = DsChecks(ds_domain, "ArtefactChecks").function("W-REQ-NO-VERIFICATION")
        assert "void ArtefactChecks::reqNoVerification(const Context& context, std::vector<drift::core::finding::Finding>& out) {" in text
        assert 'for (const auto& r : model.index().ofKind("verifies")) verifies_to.insert(r.to);' in text
        assert "if (r.expected || r.kind != model::Kind::Requirement) continue;" in text
        assert "if (r_status_at == r.fields.end()) continue;" in text
        assert ('out.push_back(context.metamodel().finding(model::Code::W_REQ_NO_VERIFICATION, '
                'r.id + " is approved and nothing verifies it", r.location, r.id));') in text

    def test_a_field_with_a_default_reads_it_where_nothing_is_written(self, ds_domain):
        text = DsChecks(ds_domain, "C").function("W-VER-NO-TEST")
        assert 'const std::string v_tests = v_tests_at == v.fields.end() ? std::string("") : v_tests_at->second;' in text
        assert "if (v_tests.empty())" in text

    def test_a_code_with_no_check_or_an_untranslatable_one_is_refused(self, ds_domain):
        with pytest.raises(ValueError, match="the domain has 0 checks of W-NONE"):
            DsChecks(ds_domain, "C").function("W-NONE")
        with pytest.raises(ValueError, match="no call no-cycle"):
            DsChecks(ds_domain, "C").function("E-CYCLE")

    def test_a_binding_named_as_the_members_own_names_is_refused(self, ds_domain):
        ds_domain.domain["checks"][0]["for"][0]["var"] = "model"
        with pytest.raises(ValueError, match="binds model, a name the generated member takes"):
            DsChecks(ds_domain, "C").function("W-REQ-NO-VERIFICATION")

    def test_the_header_declares_one_static_member_per_code_under_dss_guard(self, ds_domain):
        text = DsChecks(ds_domain, "ArtefactChecks").header(["W-VER-NO-TEST"], "drift/ds/check/ArtefactChecks.hpp")
        assert "#ifndef DRIFTSPEC_CHECK_ARTEFACTCHECKS_HPP" in text and "class ArtefactChecks {" in text
        assert "  static void verNoTest(const Context& context, std::vector<drift::core::finding::Finding>& out);" in text

    def test_an_if_takes_its_condition_in_one_pair_of_parentheses(self):
        assert DsChecks.bare("(a == 0)") == "(a == 0)"
        assert DsChecks.bare("(a) && (b)") == "((a) && (b))"
        assert DsChecks.bare("x.empty()") == "(x.empty())"
