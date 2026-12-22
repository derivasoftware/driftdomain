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
