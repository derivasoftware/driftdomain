import pytest

from driftdomain.ir.dsexpressions import DsExpressions

__covers__ = (DsExpressions,)


@pytest.fixture
def x(ds_domain):
    return DsExpressions(ds_domain, {"v": "artefacts.verification", "r": "artefacts.requirement"})


class TestDsExpressions:
    def test_a_field_is_read_once_with_its_default_when_it_has_one(self, x):
        assert x.expr({"path": ["v", "tests"]}) == "v_tests"
        assert x.expr({"path": ["v", "method"]}) == "v_method"
        assert x.reads == {"v_tests": ("v", "tests", ""), "v_method": ("v", "method", None)}

    def test_a_bare_word_or_an_enum_is_a_text(self, x):
        assert x.expr({"op": "==", "l": {"path": ["v", "method"]}, "r": {"path": ["test"]}}) == '(v_method == std::string("test"))'
        assert x.expr({"enum": "approved"}) == 'std::string("approved")'

    def test_an_inverse_is_a_set_collected_from_the_index(self, x):
        assert x.expr({"call": "empty", "args": [{"path": ["r", "verified-by"]}]}) == "(verifies_to.count(r.id) == 0)"
        assert x.expr({"call": "written", "args": [{"path": ["v", "verifies"]}]}) == "(verifies_from.count(v.id) != 0)"
        assert x.sets == {"verifies_to": ("verifies", "to"), "verifies_from": ("verifies", "from")}

    def test_written_reads_whether_the_field_is_there(self, x):
        assert x.expr({"call": "written", "args": [{"path": ["v", "method"]}]}) == '(v.fields.count("method") > 0)'

    def test_a_form_ds_checks_lack_is_refused(self, x):
        with pytest.raises(ValueError, match="ds checks have no call no-cycle"):
            x.expr({"call": "no-cycle", "args": [{"path": ["r", "verified-by"]}]})
        with pytest.raises(ValueError, match="ds checks have no form"):
            x.expr({"op": "<", "l": {"lit": 1}, "r": {"lit": 2}})

    def test_a_message_joins_its_text_and_its_keys(self, x):
        assert x.message("{v} names {v.method}") == 'v.id + " names " + v_method'
