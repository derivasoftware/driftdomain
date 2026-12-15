import pytest

from driftdomain.ir.attribute import Attribute
from driftdomain.ir.enumeration import Enumeration
from driftdomain.ir.pytypes import PyTypes

__covers__ = (PyTypes,)

STATUS = Enumeration("t", "status", ["draft", "approved"])


class TestPyTypes:
    def test_a_primitive_or_a_quantity_is_its_python_type(self):
        assert [PyTypes.element(t) for t in ("text", "date", "int", "float", "bool", "quantity<s>")] == [
            "str", "str", "int", "float", "bool", "float"]

    def test_a_list_is_a_tuple_a_set_a_frozenset_a_map_a_dict_at_any_depth(self):
        assert PyTypes.element("list<text>") == "tuple[str, ...]"
        assert PyTypes.element("set<int>") == "frozenset[int]"
        assert PyTypes.element("map<text, list<int>>") == "dict[str, tuple[int, ...]]"
        assert PyTypes.element("list<map<text, text>>") == "tuple[dict[str, str], ...]"

    def test_an_enum_inside_a_collection_is_its_enum_class(self):
        assert PyTypes.element("set<status>", {"status": STATUS}) == "frozenset[Status]"
        assert PyTypes.element("map<text, status>", {"status": STATUS}) == "dict[str, Status]"

    def test_a_type_with_no_python_form_is_refused(self):
        with pytest.raises(ValueError, match="no Python type for names"):
            PyTypes.element("names")

    def test_a_map_splits_at_the_comma_outside_its_brackets(self):
        assert PyTypes.split("text, map<text, int>") == ("text", "map<text, int>")
        with pytest.raises(ValueError, match="no key and value"):
            PyTypes.split("text")

    def test_the_value_is_the_enum_or_the_element(self):
        assert PyTypes.value(Attribute("s", {"enum": "status"}, False, None, False, STATUS, "t:item")) == "Status"
        assert PyTypes.value(Attribute("n", "list<text>", False, None, False, None, "t:item")) == "tuple[str, ...]"

    def test_an_optional_attribute_with_no_default_may_be_none(self):
        assert PyTypes.annotation(Attribute("n", "text", True, None, False, None, "t:item")) == "str | None"
        assert PyTypes.annotation(Attribute("n", "text", True, "x", True, None, "t:item")) == "str"

    def test_the_default_is_the_domains_none_or_no_default(self):
        assert PyTypes.default(Attribute("s", {"enum": "status"}, False, "draft", True, STATUS, "t:item")) == 'Status("draft")'
        assert PyTypes.default(Attribute("n", "text", True, None, False, None, "t:item")) == "None"
        assert PyTypes.default(Attribute("n", "text", False, None, False, None, "t:item")) is None

    def test_a_literal_is_written_as_its_type_holds_it(self):
        assert PyTypes.literal([], None, "list<text>", {}) == "()"
        assert PyTypes.literal(["a"], None, "list<text>", {}) == "('a',)"
        assert PyTypes.literal(["draft"], None, "set<status>", {"status": STATUS}) == 'frozenset({Status("draft")})'
        assert PyTypes.literal([], None, "set<status>", {"status": STATUS}) == "frozenset()"
        assert PyTypes.literal({"a": "b"}, None, "map<text, text>", {}) == "{'a': 'b'}"
        assert PyTypes.literal(False, None, "bool", {}) == "False"

    def test_a_collection_is_a_tuple_or_a_frozenset_of_its_members(self):
        assert PyTypes.collection(["a", "b"], "list<", "text", {}) == "('a', 'b',)"
        assert PyTypes.collection(["draft"], "set<", "status", {"status": STATUS}) == 'frozenset({Status("draft")})'
        assert PyTypes.collection([], "set<", "text", {}) == "frozenset()"
