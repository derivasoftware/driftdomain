import pytest

from driftdomain.ir.dschecks import DsChecks

__covers__ = (DsChecks,)


class TestDsChecks:
    def test_a_code_is_a_member_by_its_words_after_the_severity(self):
        assert DsChecks.member("W-REQ-NO-VERIFICATION") == "reqNoVerification"

    def test_a_member_checks_one_entity_and_reports_with_the_metamodels_finding(self, ds_domain):
        decl, text, sets = DsChecks(ds_domain, "ArtefactChecks").function("W-REQ-NO-VERIFICATION")
        assert ("void ArtefactChecks::reqNoVerification(const Context& context, const std::unordered_set<std::string_view>& "
                "verifies_to, const model::Entity& r, std::vector<drift::core::finding::Finding>& out) {") in text
        assert '  static const std::string kStatus("status");' in text
        assert "  if (r_status_at == r.fields.end()) return;" in text and '  if (!(r_status == "approved")) return;' in text
        assert ('out.push_back(context.metamodel().finding(model::Code::W_REQ_NO_VERIFICATION, '
                'r.id + " is approved and nothing verifies it", r.location, r.id));') in text
        assert sets == {"verifies_to": ("verifies", "to")} and "static void reqNoVerification(" in decl

    def test_a_field_only_the_assertion_reads_is_read_after_the_where_holds(self, ds_domain):
        _, text, _ = DsChecks(ds_domain, "C").function("W-VER-NO-TEST")
        assert text.index('if (!(v_method == "test")) return;') < text.index("v.fields.find(kTests)")
        assert "const std::string& v_tests = v_tests_at == v.fields.end() ? kEmpty : v_tests_at->second;" in text

    def test_run_makes_each_set_once_then_walks_the_entities_once_by_kind(self, ds_domain):
        c = DsChecks(ds_domain, "ArtefactChecks")
        text = c.source(["W-REQ-NO-VERIFICATION", "W-VER-NO-TEST"], "drift/ds/check/ArtefactChecks.hpp")
        run = text[text.index("void ArtefactChecks::run("):text.index("// W-REQ-NO-VERIFICATION")]
        assert run.count("for (const auto& entry : model.entities())") == 1
        assert "verifies_to.reserve(verifies_to_count);" in run
        assert "index.visitOfKind(kVerifies, [&verifies_to](const model::Relation& relation) { verifies_to.insert(relation.to); });" in run
        assert "      case model::Kind::Requirement:\n        reqNoVerification(context, verifies_to, e, out);" in run
        assert "      case model::Kind::Verification:\n        verNoTest(context, e, out);" in run

    def test_a_code_with_no_check_or_an_untranslatable_one_is_refused(self, ds_domain):
        with pytest.raises(ValueError, match="the domain has 0 checks of W-NONE"):
            DsChecks(ds_domain, "C").function("W-NONE")
        with pytest.raises(ValueError, match="no call no-cycle"):
            DsChecks(ds_domain, "C").function("E-CYCLE")

    def test_a_binding_named_as_the_members_own_names_is_refused(self, ds_domain):
        ds_domain.domain["checks"][0]["for"][0]["var"] = "model"
        with pytest.raises(ValueError, match="binds model, a name the generated member takes"):
            DsChecks(ds_domain, "C").function("W-REQ-NO-VERIFICATION")

    def test_the_header_declares_run_and_a_private_member_per_code_under_dss_guard(self, ds_domain):
        text = DsChecks(ds_domain, "ArtefactChecks").header(["W-VER-NO-TEST"], "drift/ds/check/ArtefactChecks.hpp")
        assert "#ifndef DRIFTSPEC_CHECK_ARTEFACTCHECKS_HPP" in text and "class ArtefactChecks {" in text
        assert text.index("  static void run(const Context& context,") < text.index(" private:") < text.index("static void verNoTest(")

    def test_an_if_takes_its_condition_in_one_pair_of_parentheses(self):
        assert DsChecks.bare("(a == 0)") == "(a == 0)"
        assert DsChecks.bare("(a) && (b)") == "((a) && (b))"
        assert DsChecks.bare("x.empty()") == "(x.empty())"
