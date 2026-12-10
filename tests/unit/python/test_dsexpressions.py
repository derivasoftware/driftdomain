import pytest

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
        with pytest.raises(ValueError, match="ds checks have no form"):
            x.expr({"quant": "any", "in": {"path": ["r", "refines"]}, "var": "s", "where": {"lit": True}})
        with pytest.raises(ValueError, match="no path v.method"):  # W reads s alone
            x.expr(any_over("refines", {"call": "written", "args": [{"path": ["v", "method"]}]}))


class TestDsExpressionsTexts:
    def test_kind_is_the_metamodels_name_and_a_named_text_its_local(self, x):
        """DS-1031: kind(x) is nameOf(x.kind); a binding over unknown(x) or a value is read by its name."""
        assert x.expr({"call": "kind", "args": [{"path": ["v"]}]}) == "context.metamodel().nameOf(v.kind)"
        x.texts["k"] = "k"
        assert x.message("{v} has '{k}'") == 'v.id + " has \'" + k + "\'"'
        with pytest.raises(ValueError, match="ds checks have no kind of"):
            x.expr({"call": "kind", "args": [{"path": ["v", "method"]}]})

    def test_a_kind_ds_names_without_diagram_is_named_by_its_diagram_name(self, ds_domain):
        """DS-1031: the mapping's diagram_named kinds, as ds's messages write them (Identity::diagramName)."""
        ds_domain.diagram_named = {"Verification"}
        x = DsExpressions(ds_domain, {"v": "artefacts.verification", "r": "artefacts.requirement"})
        assert x.message("{v} and {r}") == 'model::Identity(v.id).diagramName() + " and " + r.id'
        assert x.uses == {"identity"}

    def test_a_base_with_a_kind_ds_names_without_diagram_below_it_is_named_so(self, ds_domain):
        """DS-1032: over a base, {x} is a diagram's name when any kind descending from it is one ds names so."""
        ds_domain.diagram_named = {"Verification"}
        x = DsExpressions(ds_domain, {"a": "common.artefact"})
        assert x.message("{a}") == "model::Identity(a.id).diagramName()"
