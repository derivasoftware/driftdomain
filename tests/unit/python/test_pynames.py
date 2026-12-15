from driftdomain.ir.kind import Kind
from driftdomain.ir.pynames import PyNames

__covers__ = (PyNames,)


def kind(name: str) -> Kind:
    return Kind(f"d:{name}", "d", name, None, None)


class TestPyNames:
    def test_a_class_is_named_by_the_last_word_of_its_kind(self):
        assert PyNames.classes([kind("structure.members.method"), kind("theme")]) == {
            "d:structure.members.method": "Method", "d:theme": "Theme"}

    def test_kinds_ending_with_the_same_word_are_named_by_every_word(self):
        named = PyNames.classes([kind("common.structure"), kind("views.structure"), kind("structure.class")])
        assert named == {"d:common.structure": "CommonStructure", "d:views.structure": "ViewsStructure",
                         "d:structure.class": "Class"}

    def test_a_field_spells_dashes_and_dots_as_underscores(self):
        assert PyNames.field("constrained-by") == "constrained_by"
        assert PyNames.field("local.x") == "local_x"
        assert PyNames.field("2nd") == "_2nd"

    def test_a_keyword_or_a_name_the_class_has_gains_an_underscore(self):
        assert PyNames.field("from") == "from_"
        assert PyNames.field("id") == "id_"
        assert PyNames.field("json") == "json_"
        assert PyNames.field("model_name") == "model_name_"
        assert PyNames.field("dd_kind") == "dd_kind_"
