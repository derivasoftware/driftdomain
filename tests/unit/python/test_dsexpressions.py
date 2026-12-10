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
