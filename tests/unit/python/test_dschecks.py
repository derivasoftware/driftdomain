import pytest

from conftest import ARITY, SIGNATURE, arity_domain, signature_domain
from driftdomain.ir.dschecks import DsChecks

__covers__ = (DsChecks,)


class TestDsChecks:
    def test_a_code_is_a_member_by_its_words_after_the_severity(self):
        assert DsChecks.member("W-REQ-NO-VERIFICATION") == "reqNoVerification"

    def test_a_member_checks_one_entity_and_reports_with_the_metamodels_finding(self, ds_domain):
        [(member, decl, text, sets, kind)] = DsChecks(ds_domain, "ArtefactChecks").functions("W-REQ-NO-VERIFICATION")
        assert (member, kind) == ("reqNoVerification", ["Requirement"])
        assert ("void ArtefactChecks::reqNoVerification(const Context& context, const std::unordered_set<std::string_view>& "
                "verifies_to, const model::Entity& r, std::vector<drift::core::finding::Finding>& out) {") in text
        assert '  static const std::string kStatus("status");' in text
        assert "  if (r_status_at == r.fields.end()) return;" in text and '  if (!(r_status == "approved")) return;' in text
        assert ('out.push_back(context.metamodel().finding(model::Code::W_REQ_NO_VERIFICATION, '
                'r.id + " is approved and nothing verifies it", r.location, r.id));') in text
        assert sets == {"verifies_to": ("verifies", "to")} and "static void reqNoVerification(" in decl

    def test_a_field_only_the_assertion_reads_is_read_after_the_where_holds(self, ds_domain):
        [(_, _, text, _, _)] = DsChecks(ds_domain, "C").functions("W-VER-NO-TEST")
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
            DsChecks(ds_domain, "C").functions("W-NONE")
        with pytest.raises(ValueError, match="no call no-cycle"):
            DsChecks(ds_domain, "C").functions("E-CYCLE")

    def test_a_check_placed_but_at_a_member_it_binds_is_refused_and_closing_only_under_a_cycle_binding(self, ds_domain):
        """DS-1049: a finding is placed at its subject or at a member the check binds; closing(c) places a cycle
        binding's finding (DS-1051), refused under any other binding."""
        ds_domain.domain["checks"][0]["place"] = {"call": "closing", "args": [{"path": ["r"]}]}
        with pytest.raises(ValueError, match="W-REQ-NO-VERIFICATION is placed at .* closing\\(c\\) places only a cycle binding's"):
            DsChecks(ds_domain, "C").functions("W-REQ-NO-VERIFICATION")

    HELD = {"code": "E-HELD", "severity": "error",
            "for": [{"var": "r", "entity": "artefacts.requirement"}, {"var": "v", "in": {"path": ["r", "verifications"]}}],
            "where": {"path": ["r", "extension"]},
            "assert": {"mode": "never", "expr": {"op": "==", "l": {"path": ["v", "method"]}, "r": {"lit": "test"}}},
            "place": {"path": ["v"]},
            "values": {"member": {"path": ["v", "name"]}},
            "message": "{r} holds {member}"}

    def test_a_member_binding_is_a_loop_over_the_members_the_holder_holds_by_the_ref(self, ds_domain):
        """DS-1049: for K c, m in c.R: the check over c, then over each m c's R holds, from an index made once."""
        ds_domain.domain["checks"].append(self.HELD)
        [(member, _, text, reads, kinds)] = DsChecks(ds_domain, "C").functions("E-HELD")
        assert (member, kinds) == ("held", ["Requirement"])
        assert reads == {"verifications_held": ("members", ("contains", ("Verification",)))}
        assert ("const std::unordered_map<std::string_view, std::vector<const model::Entity*>>& verifications_held, "
                "const model::Entity& r,") in text
        assert "  if (!(r.has(kExtension))) return;\n" in text  # a bool attribute is a flag, as ds keeps it
        assert text.index("r.has(kExtension)") < text.index("const auto held = verifications_held.find(r.id);")
        assert "  for (const model::Entity* found : held->second) {\n    const model::Entity& v = *found;\n" in text
        assert "    if (v_method_at == v.fields.end()) continue;" in text  # a member's field read in its loop
        assert ('finding(model::Code::E_HELD, r.id + " holds " + member, v.location, r.id));') in text
        assert "const auto& member = v.name;" in text  # the member's name, ds's Entity::name

    def test_run_makes_each_holders_members_once_and_hands_them_to_the_check(self, ds_domain):
        ds_domain.domain["checks"].append(self.HELD)
        c = DsChecks(ds_domain, "C")
        text = c.source(["E-HELD"], "drift/ds/check/C.hpp")
        run = text[text.index("void C::run("):text.index("// E-HELD")]
        assert run.count("std::unordered_map<std::string_view, std::vector<const model::Entity*>> verifications_held;") == 1
        assert "index.visitOfKind(kContains, [&model, &verifications_held](const model::Relation& relation) {" in run
        assert "(member->kind == model::Kind::Verification)) verifications_held[relation.from].push_back(member);" in run
        assert "held(context, verifications_held, e, out);" in run
        assert "#include <unordered_map>" in text and "#include <unordered_map>" in c.header(["E-HELD"], "drift/ds/check/C.hpp")
        assert "#include <unordered_map>" not in DsChecks(ds_domain, "C").header(["W-VER-NO-TEST"], "drift/ds/check/C.hpp")

    def test_a_member_binding_over_no_ref_of_the_entity_is_refused(self, ds_domain):
        ds_domain.domain["checks"].append({**self.HELD, "for": [self.HELD["for"][0], {"var": "v", "in": {"path": ["r", "none"]}}]})
        with pytest.raises(ValueError, match="E-HELD binds other than one entity"):
            DsChecks(ds_domain, "C").functions("E-HELD")

    def test_a_binding_named_as_the_members_own_names_is_refused(self, ds_domain):
        ds_domain.domain["checks"][0]["for"][0]["var"] = "model"
        with pytest.raises(ValueError, match="binds model, a name the generated member takes"):
            DsChecks(ds_domain, "C").functions("W-REQ-NO-VERIFICATION")

    def test_the_header_declares_run_and_a_private_member_per_code_under_dss_guard(self, ds_domain):
        text = DsChecks(ds_domain, "ArtefactChecks").header(["W-VER-NO-TEST"], "drift/ds/check/ArtefactChecks.hpp")
        assert "#ifndef DRIFTSPEC_CHECK_ARTEFACTCHECKS_HPP" in text and "class ArtefactChecks {" in text
        assert text.index("  static void run(const Context& context,") < text.index(" private:") < text.index("static void verNoTest(")

    def test_a_code_of_several_checks_is_a_member_per_check_numbered_and_each_walked_under_its_kind(self, ds_domain):
        """DS-1028: W-PARENT-IGNORED is checked on requirements and on verifications, in the domain's order."""
        parent = {"op": "in", "l": {"lit": "title"}, "r": {"call": "unknown", "args": [{"path": ["x"]}]}}
        for entity in ("artefacts.requirement", "artefacts.verification"):
            ds_domain.domain["checks"].append({"code": "W-PARENT-IGNORED", "severity": "warning",
                                               "for": [{"var": "x", "entity": entity}],
                                               "assert": {"mode": "never", "expr": parent}, "message": "{x} has it"})
        c = DsChecks(ds_domain, "ArtefactChecks")
        assert [(m, k) for m, _, _, _, k in c.functions("W-PARENT-IGNORED")] == [
            ("parentIgnored1", ["Requirement"]), ("parentIgnored2", ["Verification"])]
        text = c.source(["W-VER-NO-TEST", "W-PARENT-IGNORED"], "drift/ds/check/ArtefactChecks.hpp")
        assert "      case model::Kind::Verification:\n        verNoTest(context, e, out);\n" \
               "        parentIgnored2(context, e, out);\n        break;\n" in text
        assert "      case model::Kind::Requirement:\n        parentIgnored1(context, e, out);\n" in text
        assert text.count("// W-PARENT-IGNORED\nvoid ArtefactChecks::parentIgnored") == 2
        header = c.header(["W-PARENT-IGNORED"], "drift/ds/check/ArtefactChecks.hpp")
        assert "static void parentIgnored1(" in header and "static void parentIgnored2(" in header

    def test_a_code_of_several_checks_is_refused_when_one_is(self, ds_domain):
        ds_domain.domain["checks"].append({**ds_domain.domain["checks"][2], "code": "W-VER-NO-TEST"})
        with pytest.raises(ValueError, match="no call no-cycle"):
            DsChecks(ds_domain, "C").functions("W-VER-NO-TEST")

    def test_a_regex_is_a_static_of_its_check_and_pieces_a_member_written_only_when_a_check_needs_them(self, ds_domain):
        """DS-1029: the files ds is built with keep their includes and members."""
        ds_domain.domain["checks"].append({
            "code": "W-TEXT", "severity": "warning", "for": [{"var": "v", "entity": "artefacts.verification"}],
            "assert": {"mode": "always", "expr": {"op": "and",
                "l": {"call": "matches", "args": [{"path": ["v", "method"]}, {"lit": "^t"}]},
                "r": {"op": "<", "l": {"call": "count", "args": [{"call": "split", "args": [
                    {"path": ["v", "method"]}, {"lit": ","}]}]}, "r": {"lit": 2}}}},
            "message": "{v}"})
        plain = DsChecks(ds_domain, "C")
        assert "<regex>" not in plain.source(["W-VER-NO-TEST"], "c.hpp")
        assert "pieces" not in plain.header(["W-VER-NO-TEST"], "drift/ds/check/C.hpp")
        c = DsChecks(ds_domain, "C")
        text = c.source(["W-TEXT"], "c.hpp")
        assert "#include <cstddef>\n#include <regex>\n" in text
        assert '  static const std::regex kPattern1("^t");  // built once\n' in text
        assert "std::size_t C::pieces(std::string_view t, std::string_view sep) {" in text
        header = c.header(["W-TEXT"], "drift/ds/check/C.hpp")
        assert "#include <cstddef>\n#include <string>\n#include <string_view>" in header
        assert "  static std::size_t pieces(std::string_view t, std::string_view sep);" in header

    def test_a_closure_is_made_in_run_once_before_the_walk_and_handed_to_its_check(self, ds_domain):
        """DS-1030: the relation indexed once by the end a step back starts at, one pass from where W holds."""
        ds_domain.entities["artefacts.requirement"]["refs"].append(
            {"name": "refines", "target": "artefacts.requirement", "min": 0, "max": None, "base": "traces",
             "inverse": "refined-by", "rules": []})
        ds_domain.domain["checks"].append({
            "code": "W-UNREACHED", "severity": "warning", "for": [{"var": "r", "entity": "artefacts.requirement"}],
            "assert": {"mode": "always", "expr": {"quant": "any", "in": {"call": "closure", "args": [
                {"path": ["r", "refined-by"]}]}, "var": "s", "where": {"op": "not", "e": {"call": "empty", "args": [
                    {"path": ["s", "verified-by"]}]}}}},
            "message": "{r}"})
        c = DsChecks(ds_domain, "C")
        text = c.source(["W-UNREACHED"], "c.hpp")
        run = text[text.index("void C::run("):text.index("// W-UNREACHED")]
        assert "#include <string_view>\n#include <unordered_map>\n" in text
        assert run.index("verifies_to.insert(relation.to)") < run.index("std::unordered_set<std::string_view> refined_by_reaching;")
        assert "index.visitOfKind(kRefines, [&back](const model::Relation& relation) { back[relation.from].push_back(relation.to); });" in run
        assert "    const auto holds = [&](const model::Entity& s) { return !((verifies_to.count(s.id) == 0)); };" in run
        assert "if (seed.second.kind == model::Kind::Requirement && holds(seed.second)) todo.push_back(seed.second.id);" in run
        assert "if (refined_by_reaching.insert(from).second) todo.push_back(from);  // each id once: a cycle ends" in run
        assert run.index("refined_by_reaching.insert") < run.index("for (const auto& entry : model.entities())")
        assert "unreached(context, refined_by_reaching, e, out);" in run
        assert "<unordered_map>" not in DsChecks(ds_domain, "C").source(["W-VER-NO-TEST"], "c.hpp")

    def test_two_checks_reading_one_name_as_two_sets_are_refused(self, ds_domain):
        c = DsChecks(ds_domain, "C")
        with pytest.raises(ValueError, match="two checks of C read x as two different sets"):
            c.run([("a", {"x": ("verifies", "to")}, ["Requirement"]), ("b", {"x": ("verifies", "from")}, ["Verification"])])

    UNKNOWN = {"code": "W-FIELD-UNKNOWN", "severity": "warning",
               "for": [{"var": "v", "entity": "artefacts.verification"},
                       {"var": "k", "in": {"call": "unknown", "args": [{"path": ["v"]}]}}],
               "values": {"kind": {"call": "kind", "args": [{"path": ["v"]}]}},
               "message": "{kind} {v} has a field '{k}' that a {kind} does not declare"}

    def test_a_binding_over_unknown_is_a_loop_over_the_fields_the_metamodel_does_not_declare(self, ds_domain):
        """DS-1031: no assertion, so each binding is said; values are locals the message reads."""
        ds_domain.domain["checks"].append(dict(self.UNKNOWN))
        [(_, _, text, _, _)] = DsChecks(ds_domain, "C").functions("W-FIELD-UNKNOWN")
        assert ("  for (const auto& field : v.fields) {\n"
                "    if (context.metamodel().fieldOf(v.kind, field.first) != nullptr) continue;  // declared\n"
                "    const std::string& k = field.first;\n"
                "    const auto& kind = context.metamodel().nameOf(v.kind);\n"
                "    out.push_back(context.metamodel().finding(model::Code::W_FIELD_UNKNOWN, kind + \" \" + v.id + "
                "\" has a field '\" + k + \"' that a \" + kind + \" does not declare\", v.location, v.id));\n  }\n") in text
        assert " if " not in text.split("continue;")[1]  # nothing asserted: every binding said

    def test_a_check_over_the_fields_no_kind_declares_needs_no_step(self, ds_domain):
        """DS-1106 (w2:pS): every field a step of ds writes is one its metamodel declares (derived), so a check over the
        fields no kind declares reads none a step writes, and needs no step for them."""
        ds_domain.domain["checks"].append(dict(self.UNKNOWN))
        checks = DsChecks(ds_domain, "FieldChecks")
        checks.domain.steps = self.STEPS
        checks.source(["W-FIELD-UNKNOWN"], "drift/ds/check/FieldChecks.hpp")
        assert checks.fields == set()
        assert "FieldChecks::needs() { return {}; }" in checks.source(["W-FIELD-UNKNOWN"], "drift/ds/check/FieldChecks.hpp")

    def test_an_assertion_under_a_binding_over_unknown_is_asked_of_each_field(self, ds_domain):
        never = {"mode": "never", "expr": {"op": "==", "l": {"path": ["k"]}, "r": {"lit": "parent"}}}
        ds_domain.domain["checks"].append({**self.UNKNOWN, "assert": never})
        [(_, _, text, _, _)] = DsChecks(ds_domain, "C").functions("W-FIELD-UNKNOWN")
        assert ('    if (k == "parent") {\n      const auto& kind = context.metamodel().nameOf(v.kind);\n'
                '      out.push_back(') in text  # a value the test does not read is built only when broken

    def test_a_value_the_assertion_reads_is_built_before_it(self, ds_domain):
        never = {"mode": "never", "expr": {"op": "==", "l": {"path": ["kind"]}, "r": {"lit": "rule"}}}
        ds_domain.domain["checks"].append({**self.UNKNOWN, "assert": never})
        [(_, _, text, _, _)] = DsChecks(ds_domain, "C").functions("W-FIELD-UNKNOWN")
        assert ('    const auto& kind = context.metamodel().nameOf(v.kind);\n    if (kind == "rule")\n'
                '      out.push_back(') in text

    def test_any_other_second_binding_or_a_name_the_member_takes_is_refused(self, ds_domain):
        other = {"var": "k", "in": {"call": "unknown", "args": [{"path": ["w"]}]}}
        ds_domain.domain["checks"].append({**self.UNKNOWN, "for": [self.UNKNOWN["for"][0], other]})
        with pytest.raises(ValueError, match="binds other than one entity"):
            DsChecks(ds_domain, "C").functions("W-FIELD-UNKNOWN")
        ds_domain.domain["checks"][-1] = {**self.UNKNOWN, "values": {"field": {"call": "kind", "args": [{"path": ["v"]}]}}}
        with pytest.raises(ValueError, match="names field, a name the generated member takes"):
            DsChecks(ds_domain, "C").functions("W-FIELD-UNKNOWN")

    def test_a_module_takes_a_codes_checks_over_its_own_kinds(self, ds_domain):
        """DS-1031: W-FIELD-UNKNOWN is checked in every module, each module its own kinds."""
        ds_domain.domain["checks"].append(dict(self.UNKNOWN))
        assert len(DsChecks(ds_domain, "C", "artefacts").functions("W-FIELD-UNKNOWN")) == 1
        with pytest.raises(ValueError, match="the domain has 0 checks of W-FIELD-UNKNOWN"):
            DsChecks(ds_domain, "C", "structure").functions("W-FIELD-UNKNOWN")

    def test_a_check_over_a_base_is_asked_of_every_kind_descending_from_it_in_its_module(self, ds_domain):
        """DS-1032: common.artefact is no kind of ds; its check runs under requirement and verification."""
        ds_domain.domain["checks"].append({**self.UNKNOWN, "for": [{"var": "v", "entity": "common.artefact"},
                                                                   self.UNKNOWN["for"][1]]})
        [(member, _, _, _, kinds)] = DsChecks(ds_domain, "C", "artefacts").functions("W-FIELD-UNKNOWN")
        assert kinds == ["Requirement", "Verification"]
        run = DsChecks(ds_domain, "C").run([(member, {}, kinds)])
        assert ("      case model::Kind::Requirement:\n        fieldUnknown(context, e, out);\n        break;\n"
                "      case model::Kind::Verification:\n        fieldUnknown(context, e, out);\n") in run
        with pytest.raises(ValueError, match="the domain has 0 checks of W-FIELD-UNKNOWN"):
            DsChecks(ds_domain, "C", "structure").functions("W-FIELD-UNKNOWN")

    def test_a_base_no_kind_of_ds_descends_from_is_refused(self, ds_domain):
        ds_domain.domain["entities"].append({"name": "common.lonely", "module": ["common"], "attributes": [], "refs": []})
        ds_domain.entities["common.lonely"] = ds_domain.domain["entities"][-1]
        ds_domain.domain["checks"].append({**self.UNKNOWN, "for": [{"var": "v", "entity": "common.lonely"},
                                                                   self.UNKNOWN["for"][1]]})
        with pytest.raises(ValueError, match="over common.lonely, which is no kind of ds nor a base of one"):
            DsChecks(ds_domain, "C").functions("W-FIELD-UNKNOWN")

    LANGUAGE = {"code": "W-FIELD-UNKNOWN", "severity": "warning", "for": [{"var": "v", "entity": "artefacts.verification"}],
                "where": {"call": "written", "args": [{"path": ["v", "title"]}]},
                "values": {"one": {"call": "first", "args": [{"call": "unique", "args": [{"call": "split", "args": [
                    {"path": ["v", "title"]}, {"lit": ","}]}]}]}},
                "message": "{v} {one}"}

    def test_a_value_that_may_be_absent_says_nothing_then(self, ds_domain):
        """DS-1033: the set made once after the where, absent declared at the start, the finding only when none is."""
        ds_domain.domain["checks"].append(dict(self.LANGUAGE))
        [(_, _, text, _, _)] = DsChecks(ds_domain, "C").functions("W-FIELD-UNKNOWN")
        assert "  bool absent = false;  // a value read of none: the binding says nothing\n" in text
        assert ('  const std::set<std::string> v_title_parts = parts(v_title, ",");  // made once\n'
                '  const auto& one = first(v_title_parts, absent);\n  if (!absent) out.push_back(') in text

    def test_a_value_that_may_be_absent_under_a_binding_over_unknown_is_refused(self, ds_domain):
        ds_domain.domain["checks"].append({**self.LANGUAGE, "for": self.UNKNOWN["for"]})
        with pytest.raises(ValueError, match="may be absent under a binding over unknown"):
            DsChecks(ds_domain, "C").functions("W-FIELD-UNKNOWN")

    def test_an_enums_members_are_made_once_beside_the_keys(self):
        x = type("X", (), {"keys": {}, "patterns": {}, "members": {"kMembersA": ["x", "y"]}, "absent": False})()
        assert DsChecks.statics(x) == '  static const std::vector<std::string> kMembersA = {"x", "y"};  // made once\n'

    def test_the_helpers_and_headers_are_written_only_where_used(self, ds_domain):
        ds_domain.domain["checks"].append(dict(self.LANGUAGE))
        c = DsChecks(ds_domain, "C")
        source = c.source(["W-FIELD-UNKNOWN"], "c.hpp")
        assert "#include <set>\n" in source and "std::set<std::string> C::parts(" in source
        assert "const std::string& C::first(" in source and "C::stem(" not in source and "Spelling.hpp" not in source
        header = c.header(["W-FIELD-UNKNOWN"], "drift/ds/check/C.hpp")
        assert "#include <set>\n#include <string>\n#include <string_view>\n" in header and "static std::set<std::string> parts(" in header
        among = {"op": "in", "l": {"path": ["v", "title"]}, "r": {"call": "members", "args": [{"path": ["common.status"]}]}}
        ds_domain.domain["checks"][-1] = {**self.LANGUAGE, "where": among, "values": {}}
        found = DsChecks(ds_domain, "C").source(["W-FIELD-UNKNOWN"], "c.hpp")
        assert "#include <algorithm>\n" in found and "std::find(kMembersCommonStatus.begin()" in found
        plain = DsChecks(ds_domain, "C").source(["W-REQ-NO-VERIFICATION"], "c.hpp")
        assert "<set>" not in plain and "parts(" not in plain and "<algorithm>" not in plain

    def test_identity_is_included_only_where_a_code_names_by_the_diagram_name(self, ds_domain):
        ds_domain.diagram_name_codes = {"W-VER-NO-TEST"}
        assert '#include "drift/ds/model/Identity.hpp"' in DsChecks(ds_domain, "C").source(["W-VER-NO-TEST"], "c.hpp")
        assert "Identity.hpp" not in DsChecks(ds_domain, "C").source(["W-REQ-NO-VERIFICATION"], "c.hpp")

    def test_an_if_takes_its_condition_in_one_pair_of_parentheses(self):
        assert DsChecks.bare("(a == 0)") == "(a == 0)"
        assert DsChecks.bare("(a) && (b)") == "((a) && (b))"
        assert DsChecks.bare("x.empty()") == "(x.empty())"

    def test_a_member_binding_reaches_every_kind_of_a_base_by_the_refs_own_relation(self):
        d = arity_domain()
        checks = DsChecks(d, "BehaviourChecks", "behaviour")
        [(_, _, text, reads, kinds)] = checks.functions("E-MSG-ARITY")
        assert kinds == ["Message"] and reads == {"calls_held": ("members", ("calls", ("Operation", "Function")))}
        run = checks.run([("msgArity", reads, kinds)])
        assert "index.visitOfKind(kCalls, " in run
        assert "(member->kind == model::Kind::Operation || member->kind == model::Kind::Function))" in run

    def test_reports_at_the_member_placed_at_the_message_and_tests_a_where_that_reads_the_member_in_its_loop(self):
        [(_, _, text, _, _)] = DsChecks(arity_domain(), "BehaviourChecks", "behaviour").functions("E-MSG-ARITY")
        assert text.index("const model::Entity& o = *found;") < text.index("std::count_if(o.params.begin()")
        assert "  if (!((m.fields.find(kArgc) != m.fields.end()) && " in text and ") continue;" in text
        assert '" given", m.location, o.id));' in text

    def test_counts_the_params_that_pass_as_dss_param_records_and_reads_argc_as_a_whole_number(self):
        [(_, _, text, _, _)] = DsChecks(arity_domain(), "BehaviourChecks", "behaviour").functions("E-MSG-ARITY")
        assert ("static_cast<int>(std::count_if(o.params.begin(), o.params.end(), [&](const model::Param& p) { "
                "return !(!p.defaultValue.empty()); }))") in text
        assert "(m_argc_n <= static_cast<int>(o.params.size()))" in text
        assert "const auto parsed = std::from_chars(m_argc.data(), m_argc.data() + m_argc.size(), m_argc_n);" in text
        assert "if (parsed.ec != std::errc() || parsed.ptr != m_argc.data() + m_argc.size()) return;" in text
        assert text.index("m_argc_n = 0;") < text.index("for (const model::Entity* found")
        assert "const auto& most = std::to_string(static_cast<int>(o.params.size()));" in text
        assert '(static_cast<int>(o.params.size()) == 1 ? std::string("") : std::string("s"))' in text

    def test_kept_is_contains_for_a_member_and_the_refs_name_for_any_other(self):
        assert DsChecks.kept({"name": "methods", "base": "contains"}) == "contains"
        assert DsChecks.kept({"name": "calls", "base": "depends"}) == "calls"

    def test_a_check_reports_at_its_first_binding_or_a_member_and_is_refused_at_any_other(self):
        holding = ("o", {}, "common.callable")
        assert DsChecks.subject("E", ARITY, holding) == "o"
        assert DsChecks.subject("E", {"for": [{"var": "m"}]}, None) == "m"
        with pytest.raises(ValueError, match="reports at"):
            DsChecks.subject("E", {"for": [{"var": "m"}], "subject": {"path": ["z"]}}, None)

    def test_mentions_finds_a_path_from_a_variable_anywhere_in_an_expression(self):
        assert DsChecks.mentions(ARITY["where"], "o") and not DsChecks.mentions(ARITY["where"], "z")

    def test_a_where_that_reads_the_member_is_tested_in_its_loop_any_other_before_it(self):
        holding = ("o", {}, "common.callable")
        assert DsChecks.wheres(ARITY, "w", holding) == (None, "w")
        assert DsChecks.wheres({"where": {"path": ["m", "argc"]}}, "w", holding) == ("w", None)
        assert DsChecks.wheres(ARITY, None, holding) == (None, None)

    def test_a_members_int_field_read_as_a_number_is_refused_named(self):
        from driftdomain.ir.dsexpressions import DsExpressions

        x = DsExpressions(arity_domain(), {"m": "behaviour.message"})
        x.wholes["o_argc"] = "o"
        with pytest.raises(ValueError, match="reads o_argc of a member as a number"):
            DsChecks.whole("E-MSG-ARITY", x, {"o_argc"}, "m")
        assert DsChecks.whole("E-MSG-ARITY", x, set(), "m") == ""

    STEPS = {"linker": {"relations": ["*"]}, "behaviour": {"relations": ["calls", "sends"], "fields": ["type"]},
             "derivation": {"fields": ["language"]}, "failures": {"fields": ["escape.*", "escapes"]}}

    def test_needs_each_step_that_makes_a_relation_the_checks_read_in_key_order(self):
        """DS-1070: calls is made by ds's behaviour step, every relation by the linker; nothing read, nothing needed."""
        checks = DsChecks(arity_domain(), "BehaviourChecks")
        checks.domain.steps = self.STEPS
        assert checks.needs({"o_held": ("members", ("calls", ("Operation",)))}) == ["behaviour", "linker"]
        assert checks.needs({"verified": ("verifies", "to")}) == ["linker"]
        assert checks.needs({"refinesCycle": ("cycles", "refines")}) == ["linker"]
        assert checks.needs({}) == []

    def test_needs_each_step_that_writes_a_field_the_checks_read(self):
        """DS-1070 (w2:pS): derivation writes language, failures escape.<name>; a check over every field needs each
        step that writes one."""
        checks = DsChecks(arity_domain(), "StructureChecks")
        checks.domain.steps = self.STEPS
        checks.fields = {"language"}
        assert checks.needs({}) == ["derivation"]
        checks.fields = {"escape.read"}
        assert checks.needs({}) == ["failures"]
        assert not DsChecks.meets({"escapement"}, ["escape.*"]) and not DsChecks.meets(set(), ["*"])

    def test_a_check_over_every_field_reads_every_field(self):
        checks = DsChecks(arity_domain(), "BehaviourChecks")
        checks.source(["E-MSG-ARITY"], "drift/ds/check/BehaviourChecks.hpp")
        assert "argc" in checks.fields and "*" not in checks.fields

    def test_the_relations_of_a_closure_are_its_own_and_those_its_where_reads(self):
        spec = ("Requirement", "refines", "to", "from", "s", "w", [], (("tested", ("verifies", "to")),))
        assert DsChecks.relations({"reached": ("closure", spec)}) == {"refines", "verifies"}

    def test_the_generated_class_says_its_needs_beside_run(self):
        checks = DsChecks(arity_domain(), "BehaviourChecks")
        checks.domain.steps = self.STEPS
        header = checks.header(["E-MSG-ARITY"], "drift/ds/check/BehaviourChecks.hpp")
        source = checks.source(["E-MSG-ARITY"], "drift/ds/check/BehaviourChecks.hpp")
        assert "  static std::vector<std::string> needs();\n" in header
        assert 'std::vector<std::string> BehaviourChecks::needs() { return {"behaviour", "linker"}; }' in source

    def test_a_chain_is_a_loop_per_held_binding_and_resolvers_member_for_a_member_binding_innermost_the_where_and_report(self):
        """DS-958: for class c, i in c.realises, o in i.operations, m in member(c.inherits, o): c's realised interfaces,
        each one's operations, and the method of each one's name, ds's Resolver::member, as InterfaceContracts walks them."""
        [(member, _, text, reads, kinds)] = DsChecks(signature_domain(), "C", "structure").functions("W-INTERFACE-SIGNATURE")
        assert (member, kinds) == ("interfaceSignature", ["Class"])
        assert reads == {"realises_held": ("members", ("realises", ("Interface",))),
                         "operations_held": ("members", ("contains", ("Operation",)))}
        order = ["const auto i_holds = realises_held.find(c.id);", "if (i_holds == realises_held.end()) return;",
                 "const model::Entity& i = *i_found;", "const auto o_holds = operations_held.find(i.id);",
                 "if (o_holds == operations_held.end()) continue;", "const model::Entity& o = *o_found;",
                 "const model::Entity* m_found = context.resolver().member(c.id, o.name);",
                 "if (m_found == nullptr) continue;", "const model::Entity& m = *m_found;",
                 'if (!(context.metamodel().nameOf(m.kind) == "method")) continue;', "out.push_back("]
        assert [text.index(line) for line in order] == sorted(text.index(line) for line in order)
        assert "types(m.params, \", \") == types(o.params, \", \")" in text
        assert 'm.id + " takes and gives (" + takes + ") -> " + gives + ", and " + o.id + ", which " + c.id' in text
        assert text.rstrip().endswith("m.location, m.id));\n      }\n    }\n  }\n}")

    def test_a_chains_run_makes_each_holders_index_once_and_its_source_ds_writtentype_and_the_helpers(self):
        c = DsChecks(signature_domain(), "C", "structure")
        source = c.source(["W-INTERFACE-SIGNATURE"], "drift/ds/check/C.hpp")
        assert "index.visitOfKind(kRealises, [&model, &realises_held]" in source
        assert "(member->kind == model::Kind::Interface)) realises_held[relation.from].push_back(member);" in source
        assert "interfaceSignature(context, operations_held, realises_held, e, out);" in source
        assert '#include "drift/ds/model/WrittenType.hpp"' in source and "#include <cctype>" in source
        assert "std::string C::idea(const std::string& t) {" in source and "std::string C::types(" in source

    def test_chained_is_three_bindings_or_a_member_one_and_the_other_two_binding_forms_keep_their_writing(self):
        assert DsChecks.chained(SIGNATURE) and not DsChecks.chained(ARITY)
        assert DsChecks.chained({"for": [{"var": "c"}, {"var": "m", "in": {"call": "member", "args": []}}]})
        assert not DsChecks.chained({"for": [{"var": "c"}]})

    def test_a_member_binding_alone_after_the_first_skips_the_check_with_return(self):
        check = {**SIGNATURE, "for": [SIGNATURE["for"][0], {"var": "o", "in": {"path": ["c", "methods"]}}][:1] + [
            {"var": "m", "in": {"call": "member", "args": [{"path": ["c", "inherits"]}, {"path": ["c"]}]}}]}
        check = {**check, "assert": {"mode": "always", "expr": {"op": "==", "l": {"path": ["m", "name"]}, "r": {"lit": "x"}}},
                 "values": {}, "message": "{m}"}
        [(_, _, text, reads, _)] = DsChecks(signature_domain(check), "C", "structure").functions("W-INTERFACE-SIGNATURE")
        assert reads == {} and "if (m_found == nullptr) return;" in text
        assert 'if (!(context.metamodel().nameOf(m.kind) == "method")) return;' in text

    def test_a_chain_binding_by_another_ref_than_inherits_without_a_kind_where_or_by_no_ref_is_refused(self):
        member = {"var": "m", "in": {"call": "member", "args": [{"path": ["c", "realises"]}, {"path": ["o"]}]}}
        cases = [({**SIGNATURE, "for": SIGNATURE["for"][:3] + [member]}, "no such binding"),
                 ({**SIGNATURE, "where": None}, "its where names its kind"),
                 ({**SIGNATURE, "where": {"op": "==", "l": {"call": "kind", "args": [{"path": ["m"]}]}, "r": {"lit": "operation"}}},
                  "its where names its kind"),
                 ({**SIGNATURE, "for": SIGNATURE["for"][:1] + [{"var": "i", "in": {"path": ["c", "none"]}}] + SIGNATURE["for"][2:]},
                  "ds checks hold a member by a ref to one kind"),
                 ({**SIGNATURE, "for": SIGNATURE["for"][:1] + [{"var": "out", "in": {"path": ["c", "realises"]}}] + SIGNATURE["for"][2:]},
                  "binds out, a name the generated member takes"),
                 ({**SIGNATURE, "for": [{"var": "c", "in": {"path": ["x"]}}] + SIGNATURE["for"][1:]}, "other than one entity first")]
        for check, says in cases:  # asked of every module, so a first binding over no entity reaches the chain
            with pytest.raises(ValueError, match=says):
                DsChecks(signature_domain(check), "C").functions("W-INTERFACE-SIGNATURE")

    def test_a_chain_reports_and_places_at_a_variable_it_binds_and_refuses_a_value_that_may_be_absent(self):
        assert DsChecks.bound("E", SIGNATURE, "subject", ["c", "i", "o", "m"]) == "m"
        assert DsChecks.bound("E", {"for": []}, "place", ["c", "m"]) == "c"
        with pytest.raises(ValueError, match="ds checks name a variable they bind"):
            DsChecks.bound("E", {"subject": {"path": ["z"]}}, "subject", ["c"])
        absent = {**SIGNATURE, "values": {"first": {"call": "first", "args": [{"call": "unique", "args": [
            {"call": "split", "args": [{"path": ["m", "returns"]}, {"lit": ","}]}]}]}}}
        with pytest.raises(ValueError, match="a value that may be absent"):
            DsChecks(signature_domain(absent), "C", "structure").functions("W-INTERFACE-SIGNATURE")

    def test_a_member_bindings_entity_is_the_holders_member_the_where_names_by_kind(self):
        d = signature_domain()
        assert DsChecks(d, "C").declared("E", SIGNATURE, "m", "structure.class") == "structure.members.method"
        both = {"where": {"op": "and", "l": {"lit": True}, "r": SIGNATURE["where"]}}
        assert DsChecks(d, "C").declared("E", both, "m", "structure.class") == "structure.members.method"

