import pytest

from driftdomain.ir.attribute import Attribute
from driftdomain.ir.cpp_types import CppTypes
from driftdomain.ir.enumeration import Enumeration

__covers__ = (CppTypes,)


class TestCppTypes:
    def test_types_map_to_their_cpp_containers(self):
        assert CppTypes.element("list<text>") == "std::vector<std::string>"
        assert CppTypes.element("set<int>") == "std::set<std::int64_t>"
        assert CppTypes.element("map<text, float>") == "std::map<std::string, double>"
        assert CppTypes.element("quantity<s>") == "double"

    def test_a_type_with_no_cpp_form_is_refused(self):
        with pytest.raises(ValueError, match="no C\\+\\+ type for names"):
            CppTypes.element("names")

    def test_a_family_inside_a_map_is_refused_naming_where_the_engine_reads_it(self):
        with pytest.raises(ValueError, match="no C\\+\\+ type for name: .* read by the engine since DS-971, not yet by the generator"):
            CppTypes.element("map<text, name>")

    def test_an_optional_member_without_default_is_optional(self):
        a = Attribute("note", "text", True, None, False, None, "t:item")
        assert CppTypes.member(a) == "std::optional<std::string>"

    def test_defaults_become_initializers(self):
        status = Enumeration("t", "status", ["draft", "approved"])
        assert CppTypes.initializer(Attribute("s", {"enum": "status"}, False, "draft", True, status, ""), "draft") == "Status::draft"
        assert CppTypes.initializer(Attribute("b", "bool", False, True, True, None, ""), True) == "true"
        assert CppTypes.initializer(Attribute("l", "list<text>", False, ["a"], True, None, ""), ["a"]) == '{"a"}'

    def test_a_maps_default_is_written_as_its_pairs(self):
        a = Attribute("exit", "map<text, text>", False, {}, True, None, "t:order")
        assert CppTypes.initializer(a, {}) == "{}"
        assert CppTypes.initializer(a, {"a": "b"}) == '{{"a", "b"}}'

    def test_an_enum_inside_a_collection_is_the_enum_and_a_set_of_one_is_in_its_texts_order(self):
        mark = Enumeration("shop", "catalogue.mark", ["fragile", "cold"])
        held = {"catalogue.mark": mark}
        assert CppTypes.element("set<catalogue.mark>", held) == "drift::dd::store::EnumSet<::shop::CatalogueMark>"
        assert CppTypes.element("list<catalogue.mark>", held) == "std::vector<::shop::CatalogueMark>"
        assert CppTypes.element("map<catalogue.mark, catalogue.mark>", held) == "std::map<std::string, ::shop::CatalogueMark>"
        a = Attribute("marks", "set<catalogue.mark>", False, None, False, None, "shop:order", inner_enums={"catalogue.mark": mark})
        assert CppTypes.value(a) == "drift::dd::store::EnumSet<::shop::CatalogueMark>"
        assert CppTypes.initializer(a, ["cold"]) == "{::shop::CatalogueMark::cold}"
