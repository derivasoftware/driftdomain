import pytest

from conftest import signature_domain
from driftdomain.ir.dsexpressions import DsExpressions
from driftdomain.ir.dssignatures import DsSignatures

__covers__ = (DsSignatures,)


class TestDsSignatures:
    """DS-958, DS-1131: a signature's types as ds's InterfaceContracts compares them, through a check's expressions."""

    def test_unqualified_is_dss_idea_of_a_text_and_join_of_a_parameter_lists_unqualified_types_is_types(self):
        """DS-958: as InterfaceContracts writes a signature, through ds's own WrittenType."""
        x = DsExpressions(signature_domain(), {"m": "structure.members.method"})
        assert x.expr({"call": "unqualified", "args": [{"lit": "std::set<int>"}]}) == 'idea("std::set<int>")'
        joined = {"call": "join", "args": [{"call": "unqualified", "args": [{"call": "each", "args": [
            {"path": ["m", "params"]}, {"lit": "type"}]}]}, {"lit": ", "}]}
        assert x.expr(joined) == 'types(m.params, ", ")'
        assert {"idea", "types"} <= x.uses

    def test_join_of_an_enums_members_is_its_values_joined_once_as_a_text_and_of_no_enum_refused(self, ds_domain):
        """DS-1109: W-FIELD-VALUE names the values a closed field takes, as ds's metamodel joins them."""
        x = DsExpressions(ds_domain, {"v": "artefacts.verification"})
        members = {"call": "members", "args": [{"path": ["artefacts.method"]}]}
        assert x.expr({"call": "join", "args": [members, {"lit": ", "}]}) == '"test, review"'
        with pytest.raises(ValueError, match="no members of"):
            x.expr({"call": "join", "args": [{"call": "members", "args": [{"path": ["nothing"]}]}, {"lit": ", "}]})

    def test_members_and_types_are_the_two_lists_join_takes(self, ds_domain):
        x = DsExpressions(ds_domain, {"v": "artefacts.verification"})
        assert DsSignatures(x).members([{"call": "members", "args": [{"path": ["common.status"]}]}, {"lit": "|"}]) == '"draft|approved"'
        with pytest.raises(ValueError, match="but of a parameter list's unqualified types"):
            DsSignatures(x).types([{"call": "members", "args": []}, {"lit": ", "}])

    def test_unqualified_of_a_list_and_any_other_join_or_each_alone_are_refused(self):
        x = DsExpressions(signature_domain(), {"m": "structure.members.method"})
        each = {"call": "each", "args": [{"path": ["m", "params"]}, {"lit": "name"}]}
        for e, says in [({"call": "unqualified", "args": [each]}, "no unqualified of"),
                        ({"call": "join", "args": [{"call": "unqualified", "args": [each]}, {"lit": ", "}]}, "no join of"),
                        ({"call": "join", "args": [each, {"lit": ", "}]}, "no join of"),
                        (each, "no call each")]:
            with pytest.raises(ValueError, match=says):
                x.expr(e)

    def test_unqualified_and_join_note_the_helpers_they_need_in_the_expressions_they_serve(self):
        x = DsExpressions(signature_domain(), {"m": "structure.members.method"})
        signatures = DsSignatures(x)
        assert signatures.unqualified([{"lit": "int"}]) == 'idea("int")' and x.uses == {"idea"}
        each = {"call": "each", "args": [{"path": ["m", "params"]}, {"lit": "type"}]}
        assert signatures.join([{"call": "unqualified", "args": [each]}, {"lit": "|"}]) == 'types(m.params, "|")'
        assert x.uses == {"idea", "types"}
