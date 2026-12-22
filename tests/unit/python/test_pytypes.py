import pytest

from driftdomain.ir.pytypes import PyTypes

__covers__ = (PyTypes,)


class TestPyTypes:
    def test_a_value_is_typed_by_its_primitive(self):
        assert [PyTypes.element(t) for t in ("text", "date", "int", "float", "bool", "quantity<s>")] == [
            "str", "str", "int", "float", "bool", "float"]

    def test_a_type_with_no_python_is_refused(self):
        with pytest.raises(ValueError, match="no Python type for names"):
            PyTypes.element("names")

    def test_a_maps_types_are_split_at_the_comma_outside_brackets(self):
        assert PyTypes.split("text, map<text, int>") == ("text", "map<text, int>")
        with pytest.raises(ValueError, match="has no key and value"):
            PyTypes.split("text")
