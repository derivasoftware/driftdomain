import pytest

from conftest import arity_domain, signature_domain
from driftdomain.ir.dsexpressions import DsExpressions

__covers__ = (DsExpressions,)


@pytest.fixture
def x(ds_domain):
    return DsExpressions(ds_domain, {"v": "artefacts.verification", "r": "artefacts.requirement"})


class TestDsExpressions:
    def test_a_field_is_read_once_through_a_key_made_once_with_its_default_when_it_has_one(self, x):
        assert x.expr({"path": ["v", "tests"]}) == "v_tests"
        assert x.expr({"path": ["v", "method"]}) == "v_method"
        assert x.expr({"path": ["v", "tests"]}) == "v_tests"
        assert x.reads == {"v_tests": ("v", "kTests", "kEmpty"), "v_method": ("v", "kMethod", None)}
        assert x.keys == {"kTests": "tests", "kEmpty": "", "kMethod": "method"}

    def test_a_literal_compares_as_a_c_string_on_the_right(self, x):
        assert x.expr({"op": "==", "l": {"path": ["v", "method"]}, "r": {"path": ["test"]}}) == '(v_method == "test")'
        assert x.expr({"op": "!=", "l": {"enum": "approved"}, "r": {"path": ["r", "status"]}}) == '(r_status != "approved")'

    def test_two_literals_compared_are_refused(self, x):
        with pytest.raises(ValueError, match="comparing two literals"):
            x.expr({"op": "==", "l": {"lit": "a"}, "r": {"enum": "b"}})

    def test_a_ref_ds_keeps_as_contains_is_read_as_its_holders_members_of_the_refs_kinds(self, ds_domain):
        """DS-1096: ds relates a holder to what it holds as contains, never by the ref's name (a walkthrough to its
        steps, a package to its verifications); empty(p.verifications) reads p's contains to verifications alone, as a
        member binding reads a class's members (DS-1049)."""
        x = DsExpressions(ds_domain, {"p": "structure.package"})
        assert x.expr({"call": "empty", "args": [{"path": ["p", "verifications"]}]}) == "(verifications_held.count(p.id) == 0)"
        assert x.sets == {"verifications_held": ("members", ("contains", ("Verification",)))}

    def test_two_reads_of_one_ref_name_as_members_of_other_kinds_are_refused(self, ds_domain):
        """w2:p23 on !82: one check reading R of two holders whose R reaches other kinds; the set's name is R's, so it
        is said at generation, never one set standing for the other (across checks, DsChecks.every says it)."""
        x = DsExpressions(ds_domain, {"p": "structure.package"})
        x.expr({"call": "empty", "args": [{"path": ["p", "verifications"]}]})
        x.sets["verifications_held"] = ("members", ("contains", ("Requirement",)))  # as another holder's R would make it
        with pytest.raises(ValueError, match="no two reads of verifications as different members"):
            x.expr({"call": "empty", "args": [{"path": ["p", "verifications"]}]})

    def test_a_closure_along_a_contains_ref_or_its_inverse_is_refused(self):
        """DS-1096: a closure reads R by its name; a package's packages (contains, to its own kind) has none in ds, so
        a closure along it, or along its inverse holder, is refused (each of within()'s two refusals)."""
        import copy

        from conftest import DS_MAPPING, DS_SMALL
        from driftdomain.ir.dsdomain import DsDomain
        ir = copy.deepcopy(DS_SMALL)
        package = next(e for e in ir["domains"][0]["entities"] if e["name"] == "structure.package")
        package["refs"].append({"name": "packages", "target": "structure.package", "min": 0, "max": None, "base": "contains",
                                "inverse": "holder", "rules": []})
        x = DsExpressions(DsDomain(ir, copy.deepcopy(DS_MAPPING)), {"p": "structure.package"})
        for step in ("packages", "holder"):
            with pytest.raises(ValueError, match="ds checks have no read of packages but from its holder"):
                x.within("structure.package", step)

    def test_the_inverse_of_a_ref_ds_keeps_as_contains_is_refused(self, ds_domain):
        x = DsExpressions(ds_domain, {"v": "artefacts.verification"})
        with pytest.raises(ValueError, match="ds checks have no read of verifications but from its holder"):
            x.expr({"call": "empty", "args": [{"path": ["v", "holder"]}]})

    def test_an_inverse_or_a_ref_is_a_hash_set_of_views(self, x):
        assert x.expr({"call": "empty", "args": [{"path": ["r", "verified-by"]}]}) == "(verifies_to.count(r.id) == 0)"
        assert x.expr({"call": "written", "args": [{"path": ["v", "verifies"]}]}) == "(verifies_from.count(v.id) != 0)"
        assert x.sets == {"verifies_to": ("verifies", "to"), "verifies_from": ("verifies", "from")}

    def test_written_finds_the_field_without_copying_its_key(self, x):
        assert x.expr({"call": "written", "args": [{"path": ["v", "method"]}]}) == "(v.fields.find(kMethod) != v.fields.end())"

    def test_a_form_ds_checks_lack_is_refused(self, x):
        with pytest.raises(ValueError, match="ds checks have no call no-cycle"):
            x.expr({"call": "no-cycle", "args": [{"path": ["r", "verified-by"]}]})
        with pytest.raises(ValueError, match="ds checks have no form"):
            x.expr({"op": "contains", "l": {"lit": 1}, "r": {"lit": 2}})

    def test_a_message_joins_its_text_and_its_keys(self, x):
        assert x.message("{v} names {v.method}") == 'v.id + " names " + v_method'

    def test_a_field_in_unknown_is_written_and_undeclared_by_the_metamodel(self, x):
        """DS-1028: "parent" in unknown(v), as ds's metamodel says what a kind declares."""
        assert x.expr({"op": "in", "l": {"lit": "parent"}, "r": {"call": "unknown", "args": [{"path": ["v"]}]}}) == \
            "(v.fields.count(kParent) != 0 && context.metamodel().fieldOf(v.kind, kParent) == nullptr)"
        assert x.keys == {"kParent": "parent"}
        with pytest.raises(ValueError, match="ds checks have no form"):
            x.expr({"op": "in", "l": {"path": ["v", "method"]}, "r": {"call": "unknown", "args": [{"path": ["v"]}]}})
        with pytest.raises(ValueError, match="ds checks have no form"):
            x.expr({"op": "in", "l": {"lit": "parent"}, "r": {"call": "split", "args": [{"path": ["v", "method"]}]}})

    def test_doubled_braces_in_a_message_write_one_brace(self, x):
        """DS-1028: {{ and }} are a brace, as the engine's messages write them."""
        assert x.message("{v} has no step: write step <t> {{ ... }}") == 'v.id + " has no step: write step <t> { ... }"'
        assert x.message("{{{v}}}") == '"{" + v.id + "}"'

    def test_if_is_a_ternary_and_its_branch_reads_a_field_only_a_written_condition_chose(self, x):
        """DS-1029: only the side chosen is evaluated, as the engine's Calls::choice."""
        written = {"call": "written", "args": [{"path": ["v", "method"]}]}
        empty = {"call": "empty", "args": [{"path": ["v", "method"]}]}
        assert x.expr({"call": "if", "args": [written, empty, {"lit": False}]}) == \
            "((v.fields.find(kMethod) != v.fields.end()) ? v.fields.find(kMethod)->second.empty() : false)"
        assert x.reads == {}
        with pytest.raises(ValueError, match="no read of v.method in an if branch no written"):
            x.expr({"call": "if", "args": [written, {"lit": True}, empty]})

    def test_count_of_a_split_outside_quotes_counts_the_parts_outside_double_quotes(self, x):
        """DS-1088: count(split-outside-quotes(t, sep)), a ; between double quotes no cut, as Values::splitOutsideQuotes."""
        count = {"call": "count", "args": [{"call": "split-outside-quotes", "args": [{"path": ["v", "method"]}, {"lit": ";"}]}]}
        assert x.expr({"op": ">", "l": count, "r": {"lit": 1}}) == '(piecesOutsideQuotes(v_method, ";") > 1)'
        assert x.uses == {"quoted_pieces"}

    def test_count_of_split_is_counted_in_one_pass_and_compares_as_a_number(self, x):
        """DS-1029: count(split(t, sep)) > 1, as the engine's Values::split counts its parts."""
        count = {"call": "count", "args": [{"call": "split", "args": [{"path": ["v", "method"]}, {"lit": ";"}]}]}
        assert x.expr({"op": ">", "l": count, "r": {"lit": 1}}) == '(pieces(v_method, ";") > 1)'
        assert x.uses == {"pieces"}
        with pytest.raises(ValueError, match="ds checks have no count of"):
            x.expr({"call": "count", "args": [{"path": ["v", "tests"]}]})
        with pytest.raises(ValueError, match="ds checks have no number"):
            x.expr({"op": ">", "l": {"path": ["v", "method"]}, "r": {"lit": 1}})

    def test_matches_searches_a_regex_built_once(self, x):
        """DS-1029: std::regex_search, as the engine's Calls::matches."""
        assert x.expr({"call": "matches", "args": [{"path": ["v", "method"]}, {"lit": "^[0-9]+$"}]}) == \
            "std::regex_search(v_method, kPattern1)"
        assert x.patterns == {"kPattern1": "^[0-9]+$"} and x.uses == {"regex"}


def refining(domain):
    """The small domain with requirement refines -> requirement, inverse refined-by (DS-1030)."""
    domain.entities["artefacts.requirement"]["refs"].append(
        {"name": "refines", "target": "artefacts.requirement", "min": 0, "max": None, "base": "traces",
         "inverse": "refined-by", "rules": []})
    return DsExpressions(domain, {"r": "artefacts.requirement", "v": "artefacts.verification"})


def any_over(step, where, var="s"):
    return {"quant": "any", "in": {"call": "closure", "args": [{"path": ["r", step]}]}, "var": var, "where": where}


class TestDsExpressionsClosure:
    def test_any_over_a_closure_is_a_set_made_once_reached_backwards_along_the_relation(self, ds_domain):
        """DS-1030: x.refined-by holds s when s refines x, so a step back from s goes to what s refines."""
        x = refining(ds_domain)
        verified = {"op": "not", "e": {"call": "empty", "args": [{"path": ["s", "verified-by"]}]}}
        assert x.expr(any_over("refined-by", verified)) == "(refined_by_reaching.count(r.id) != 0)"
        target, kind, key, value, var, where, keys, sets = x.closures["refined_by_reaching"]
        assert (target, kind, key, value, var) == ("Requirement", "refines", "from", "to", "s")
        assert where == "!((verifies_to.count(s.id) == 0))" and sets == (("verifies_to", ("verifies", "to")),)
        assert x.sets == {} and x.uses == {"closure"}  # the check reads the closure, not W's sets

    def test_a_ref_steps_back_from_its_target_and_two_closures_of_one_ref_are_two_sets(self, ds_domain):
        x = refining(ds_domain)
        written = {"call": "written", "args": [{"path": ["s", "title"]}]}
        x.expr(any_over("refines", written))
        assert x.closures["refines_reaching"][1:4] == ("refines", "to", "from")
        assert x.closures["refines_reaching"][6] == (("kTitle", "title"),)
        x.expr(any_over("refines", {"lit": True}))
        assert set(x.closures) == {"refines_reaching", "refines_reaching_"}

    def test_what_the_closure_cannot_make_once_is_refused_by_name(self, ds_domain):
        x = refining(ds_domain)
        with pytest.raises(ValueError, match="no read of s.title in an if branch"):
            x.expr(any_over("refines", {"call": "empty", "args": [{"path": ["s", "title"]}]}))
        with pytest.raises(ValueError, match="no closure of verified-by that leaves artefacts.requirement"):
            x.expr(any_over("verified-by", {"lit": True}))
        with pytest.raises(ValueError, match="any binds todo, a name the closure's making takes"):
            x.expr(any_over("refines", {"lit": True}, var="todo"))
        with pytest.raises(ValueError, match="ds checks have no form"):
            x.expr({**any_over("refines", {"lit": True}), "quant": "all"})
        with pytest.raises(ValueError, match="no path v.method"):  # W reads s alone
            x.expr(any_over("refines", {"call": "written", "args": [{"path": ["v", "method"]}]}))


def told(domain):
    """The small domain with a trait whose ref about -> requirement, inverse told-by, a package and a verification hold:
    told-by reaches two kinds (DS-1108)."""
    domain.traits["artefacts.telling"] = {"name": "artefacts.telling", "attributes": [], "refs": [
        {"name": "about", "target": "artefacts.requirement", "min": 0, "max": None, "base": "traces", "inverse": "told-by",
         "rules": []}]}
    for e in ("structure.package", "artefacts.verification"):
        domain.entities[e]["traits"].append("artefacts.telling")
    return DsExpressions(domain, {"r": "artefacts.requirement", "v": "artefacts.verification"})


def any_in(step, where, var="s", at="r"):
    return {"quant": "any", "in": {"path": [at, step]}, "var": var, "where": where}


def is_kind(var, word):
    return {"op": "==", "l": {"call": "kind", "args": [{"path": [var]}]}, "r": {"lit": word}}


class TestDsExpressionsAnyAlongARef:
    def test_any_along_a_ref_is_a_set_made_once_of_the_ids_one_step_relates_to_one_where_it_holds(self, ds_domain):
        """DS-1108: v.verifies holds s when v relates to s by verifies: x is at the relation's from, s at its to."""
        x = told(ds_domain)
        approved = {"op": "==", "l": {"path": ["s", "status"]}, "r": {"enum": "approved"}}
        written = {"call": "if", "args": [{"call": "written", "args": [{"path": ["s", "status"]}]}, approved, {"lit": False}]}
        assert x.expr(any_in("verifies", written, at="v")) == "(verifies_one.count(v.id) != 0)"
        target, kind, key, value, var, where, keys, sets = x.closures["verifies_one"]
        assert (target, kind, key, value, var) == ("", "verifies", "from", "to", "s")
        assert "kStatus" in where and keys == (("kStatus", "status"),) and "closure" in x.uses

    def test_any_along_an_inverse_reads_the_relation_from_the_other_end(self, ds_domain):
        """r.verified-by holds s when s verifies r: x is at the relation's to, s at its from."""
        x = told(ds_domain)
        x.expr(any_in("verified-by", {"lit": True}))
        assert x.closures["verified_by_one"][:5] == ("", "verifies", "to", "from", "s")

    def test_an_inverse_that_reaches_several_kinds_reads_s_as_the_kind_its_where_opens_with(self, ds_domain):
        """told-by reaches a package and a verification: kind(s) == "verification" first reads s as a verification."""
        x = told(ds_domain)
        tested = {"op": "and", "l": is_kind("s", "verification"),
                  "r": {"call": "written", "args": [{"path": ["s", "tests"]}]}}
        x.expr(any_in("told-by", tested))
        assert x.closures["told_by_one"][:4] == ("", "about", "to", "from")
        assert 'context.metamodel().nameOf(s.kind) == "verification"' in x.closures["told_by_one"][5]

    def test_the_kind_a_where_opens_with_is_read_alone_or_first_of_an_and(self):
        assert DsExpressions.opening_kind(is_kind("s", "rule"), "s") == "rule"
        assert DsExpressions.opening_kind({"op": "and", "l": is_kind("s", "rule"), "r": {"lit": True}}, "s") == "rule"
        assert DsExpressions.opening_kind({"op": "and", "l": {"lit": True}, "r": is_kind("s", "rule")}, "s") is None
        assert DsExpressions.opening_kind(is_kind("t", "rule"), "s") is None and DsExpressions.opening_kind(None, "s") is None

    def test_the_helpers_a_where_calls_are_the_checks(self, ds_domain):
        x = told(ds_domain)
        pieces = {"call": "count", "args": [{"call": "split-outside-quotes", "args": [{"path": ["s", "title"]}, {"lit": ";"}]}]}
        claim = {"call": "if", "args": [{"call": "written", "args": [{"path": ["s", "title"]}]},
                                        {"op": "==", "l": pieces, "r": {"lit": 1}}, {"lit": False}]}
        x.expr(any_in("verifies", claim, at="v"))
        assert "quoted_pieces" in x.uses

    def test_what_a_step_along_a_ref_cannot_read_is_refused_by_name(self, ds_domain):
        x = told(ds_domain)
        with pytest.raises(ValueError, match="reaches 2 kinds reads s as one"):
            x.expr(any_in("told-by", {"lit": True}))
        with pytest.raises(ValueError, match="no s of kind requirement along this ref"):
            x.expr(any_in("told-by", {"op": "and", "l": is_kind("s", "requirement"), "r": {"lit": True}}))
        with pytest.raises(ValueError, match="has no ref or inverse nothing"):
            x.expr(any_in("nothing", {"lit": True}))
        with pytest.raises(ValueError, match="ds checks have no form"):
            x.expr(any_in("verified-by", {"lit": True}, var="r"))  # s is a name the check already takes
        package = DsExpressions(ds_domain, {"p": "structure.package"})
        with pytest.raises(ValueError, match="no read of verifications but from its holder"):
            package.expr(any_in("verifications", {"lit": True}, at="p"))


class TestDsExpressionsTexts:
    def test_kind_is_the_metamodels_name_and_a_named_text_its_local(self, x):
        """DS-1031: kind(x) is nameOf(x.kind); a binding over unknown(x) or a value is read by its name."""
        assert x.expr({"call": "kind", "args": [{"path": ["v"]}]}) == "context.metamodel().nameOf(v.kind)"
        x.texts["k"] = "k"
        assert x.message("{v} has '{k}'") == 'v.id + " has \'" + k + "\'"'
        with pytest.raises(ValueError, match="ds checks have no kind of"):
            x.expr({"call": "kind", "args": [{"path": ["v", "method"]}]})

    def test_a_code_ds_names_without_diagram_names_every_entity_by_its_diagram_name(self, ds_domain):
        """DS-1047: in a code the mapping's diagram_name_codes lists, every {x}, of any kind or base, is
        Identity::diagramName, as ds's checkFields writes it; elsewhere the id itself, as WalkthroughCheck writes it."""
        x = DsExpressions(ds_domain, {"v": "artefacts.verification", "a": "common.artefact"})
        assert x.message("{v} and {a}") == 'v.id + " and " + a.id' and "identity" not in x.uses
        x.diagram_names = True
        assert x.message("{v} and {a}") == 'model::Identity(v.id).diagramName() + " and " + model::Identity(a.id).diagramName()'
        assert x.uses == {"identity"}

    def test_a_kinds_written_name_is_ds_entity_name(self, ds_domain):
        """DS-1047: the mapping's written_name, an attribute ds keeps as Entity::name, always written."""
        ds_domain.written_name = {"Verification": "method"}
        x = DsExpressions(ds_domain, {"v": "artefacts.verification", "r": "artefacts.requirement"})
        assert x.message("{v} ({v.method})") == 'v.id + " (" + v.name + ")"' and x.reads == {}


TITLE = {"path": ["v", "title"]}
PARTS = {"call": "unique", "args": [{"call": "split", "args": [TITLE, {"lit": ","}]}]}
STATUS = {"call": "members", "args": [{"path": ["common.status"]}]}


class TestDsExpressionsLanguageForms:
    """DS-1033: what W-LANGUAGE-UNKNOWN reads, as the engine's Values reads it."""

    def test_unique_of_split_is_one_set_per_field_and_separator_made_once(self, x):
        assert x.expr({"call": "count", "args": [PARTS]}) == "v_title_parts.size()"
        assert x.expr({"call": "first", "args": [PARTS]}) == "first(v_title_parts, absent)"
        assert x.lists == {"v_title_parts": ("v_title", ",")}
        x.expr({"call": "unique", "args": [{"call": "split", "args": [TITLE, {"lit": ";"}]}]})
        assert x.lists["v_title_parts_"] == ("v_title", ";")
        assert x.absent and {"parts", "first"} <= x.uses

    def test_a_field_the_where_finds_written_is_read_as_any_field_in_an_if_branch(self, x):
        x.assure({"op": "and", "l": {"call": "written", "args": [TITLE]}, "r": {"lit": True}})
        assert x.sure == {("v", "title")}
        branch = {"call": "if", "args": [{"lit": True}, TITLE, {"call": "first", "args": [PARTS]}]}
        assert x.expr(branch) == '(true ? v_title : first(v_title_parts, absent))'

    def test_a_set_in_an_if_branch_of_a_field_no_where_finds_written_is_refused(self, x):
        branch = {"call": "if", "args": [{"lit": True}, {"lit": "a"}, {"call": "first", "args": [PARTS]}]}
        with pytest.raises(ValueError, match="no unique of v.title in an if branch"):
            x.expr(branch)

    def test_stem_and_one_edit_apart_are_the_helper_and_ds_spelling(self, x):
        assert x.expr({"call": "stem", "args": [TITLE]}) == "stem(v_title)"
        assert x.expr({"call": "one-edit-apart", "args": [TITLE, {"lit": "rust"}]}) == \
            'model::Spelling::oneEditApart(v_title, "rust")'
        assert {"stem", "spelling"} <= x.uses

    def test_an_enums_members_are_a_constant_and_in_them_a_find(self, x):
        assert x.expr({"op": "in", "l": TITLE, "r": STATUS}) == \
            "(std::find(kMembersCommonStatus.begin(), kMembersCommonStatus.end(), v_title) != kMembersCommonStatus.end())"
        assert x.members == {"kMembersCommonStatus": ["draft", "approved"]}

    def test_first_over_an_enums_members_is_a_lambda_absent_when_none_holds(self, x):
        e = {"quant": "first", "in": STATUS, "var": "k", "where": {"op": "==", "l": {"path": ["k"]}, "r": TITLE}}
        assert x.expr(e) == ("[&]() -> const std::string& { for (const auto& k : kMembersCommonStatus) if ((k == v_title)) "
                             "return k; absent = true; return kEmpty; }()")
        assert x.absent and "k" not in x.texts

    def test_a_pattern_written_twice_is_one_regex(self, x):
        x.expr({"call": "matches", "args": [TITLE, {"lit": "^a"}]})
        x.expr({"call": "matches", "args": [TITLE, {"lit": "^a"}]})
        x.expr({"call": "matches", "args": [TITLE, {"lit": "^b"}]})
        assert x.patterns == {"kPattern1": "^a", "kPattern2": "^b"}

    @pytest.mark.parametrize("e, refusal", [
        ({"call": "unique", "args": [TITLE]}, "no unique of"),
        ({"call": "first", "args": [TITLE]}, "no first of"),
        ({"call": "stem", "args": []}, "no stem of"),
        ({"call": "one-edit-apart", "args": [TITLE]}, "no one-edit-apart of"),
        ({"op": "in", "l": TITLE, "r": {"call": "members", "args": [{"path": ["common.colour"]}]}}, "no members of"),
        ({"quant": "first", "in": {"call": "unknown", "args": [{"path": ["v"]}]}, "var": "k"}, "no first over"),
        ({"quant": "first", "in": STATUS, "var": "v"}, "first binds v, a name the check already takes"),
    ])
    def test_any_other_shape_is_refused_by_name(self, x, e, refusal):
        with pytest.raises(ValueError, match=refusal):
            x.expr(e)

    def test_a_bool_attribute_is_a_flag_ds_keeps(self, x):
        """DS-1049: ds keeps a bool attribute as a flag (R19), written true or not at all: Entity::has, no field read."""
        assert x.expr({"path": ["r", "extension"]}) == "r.has(kExtension)"
        assert x.keys["kExtension"] == "extension" and not x.reads

    def test_rest_is_refused_the_domain_reads_a_members_own_name_as_its_label(self, x):
        """DS-1062: first(rest(split(m, "."))) was a member's own name only under an undotted holder; the domain reads
        m.label, ds's Entity::name, and a rest is no form ds checks have."""
        own = {"call": "first", "args": [{"call": "rest", "args": [{"call": "split", "args": [{"path": ["v"]}, {"lit": "."}]}]}]}
        with pytest.raises(ValueError, match="no first of"):
            x.expr(own)

    def test_a_number_compared_with_eq_is_compared_as_numbers(self):
        x = DsExpressions(arity_domain(), {"m": "behaviour.message", "o": "structure.members.operation"})
        assert x.expr({"op": "==", "l": {"path": ["m", "argc"]}, "r": {"call": "count", "args": [{"path": ["o", "params"]}]}}) \
            == "(m_argc_n == static_cast<int>(o.params.size()))"
        assert x.wholes == {"m_argc": "m"} and "whole" in x.uses
        assert x.numeric({"lit": 2}) and not x.numeric({"lit": True}) and x.typed("o", "params") == "params"
        assert x.family("common.callable") == ["structure.members.operation", "structure.function"]
        assert x.value({"call": "count", "args": [{"path": ["o", "params"]}]}).startswith("std::to_string(")

    def test_refuses_a_count_over_other_than_params_and_a_name_it_takes(self):
        x = DsExpressions(arity_domain(), {"m": "behaviour.message", "o": "structure.members.operation"})
        with pytest.raises(ValueError, match="no count over"):
            x.count_where({"quant": "count", "in": {"path": ["m", "argc"]}, "var": "p"})
        with pytest.raises(ValueError, match="count binds o"):
            x.count_where({"quant": "count", "in": {"path": ["o", "params"]}, "var": "o"})
        with pytest.raises(ValueError, match="plural takes"):
            x.plural([{"lit": 1}])

    def test_equality_compares_numbers_as_numbers_and_texts_with_the_literal_on_the_right(self):
        x = DsExpressions(arity_domain(), {"m": "behaviour.message", "o": "structure.members.operation"})
        assert x.equality({"l": {"lit": 1}, "r": {"call": "count", "args": [{"path": ["o", "params"]}]}}, "!=") \
            == "(1 != static_cast<int>(o.params.size()))"
        assert x.equality({"l": {"lit": "a"}, "r": {"path": ["m", "id"]}}, "==") == '(m.id == "a")'

    def test_presence_of_a_parameters_default_reads_dss_param_record(self):
        x = DsExpressions(arity_domain(), {"m": "behaviour.message"})
        x.records.add("p")
        assert x.presence("written", "p", "default") == "!p.defaultValue.empty()"
        assert x.presence("written", "m", "argc") == "(m.fields.find(kArgc) != m.fields.end())"

    def test_unqualified_is_dss_idea_of_a_text_and_join_of_a_parameter_lists_unqualified_types_is_types(self):
        """DS-958: as InterfaceContracts writes a signature, through ds's own WrittenType."""
        x = DsExpressions(signature_domain(), {"m": "structure.members.method"})
        assert x.expr({"call": "unqualified", "args": [{"lit": "std::set<int>"}]}) == 'idea("std::set<int>")'
        joined = {"call": "join", "args": [{"call": "unqualified", "args": [{"call": "each", "args": [
            {"path": ["m", "params"]}, {"lit": "type"}]}]}, {"lit": ", "}]}
        assert x.expr(joined) == 'types(m.params, ", ")'
        assert {"idea", "types"} <= x.uses

    def test_unqualified_of_a_list_and_any_other_join_or_each_alone_are_refused(self):
        x = DsExpressions(signature_domain(), {"m": "structure.members.method"})
        each = {"call": "each", "args": [{"path": ["m", "params"]}, {"lit": "name"}]}
        for e, says in [({"call": "unqualified", "args": [each]}, "no unqualified of"),
                        ({"call": "join", "args": [{"call": "unqualified", "args": [each]}, {"lit": ", "}]}, "no join of"),
                        ({"call": "join", "args": [each, {"lit": ", "}]}, "no join of"),
                        (each, "no call each")]:
            with pytest.raises(ValueError, match=says):
                x.expr(e)

