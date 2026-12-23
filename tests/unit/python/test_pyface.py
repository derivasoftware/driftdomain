import ast
import re

import pytest

from driftdomain.ir.clayer import CLayer
from driftdomain.ir.generator import Generator
from driftdomain.ir.model import Model
from driftdomain.ir.pyface import PyFace

__covers__ = (PyFace,)


def face(document_or_model, module="t"):
    model = document_or_model if isinstance(document_or_model, Model) else Model(document_or_model)
    return PyFace(CLayer(model, "t"), module)


def given(document, *attributes):
    document["domains"][0]["entities"][0]["attributes"] += [{"name": n, "type": t, "optional": True, "rules": []} for n, t in attributes]
    return document


class TestPyFace:
    def test_the_module_is_a_source_and_its_types_written_only_when_its_name_is_given(self, model):
        assert sorted(face(model, "things").files()) == ["dd_python.cpp", "things.pyi"]
        assert "dd_python.cpp" not in Generator(model, "t.ir.json", c_api="t").files()
        files = Generator(model, "t.ir.json", c_api="t", python="things").files()
        assert files["things.pyi"].startswith("# ") and "PyInit_things" in files["dd_python.cpp"]
        with pytest.raises(ValueError, match="over the domain's C layer"):
            Generator(model, "t.ir.json", python="things")

    def test_a_member_is_listed_with_the_number_the_c_layer_gives_it(self, model):
        source, numbers = face(model).source(), CLayer(model, "t").constants()
        assert f'{{"note", Form::Text, {numbers["FIELD"]["T_FIELD_note"]}, ' in source
        # each attribute has its slot, its base's before its own, and a kind as many as they are and its name's
        slots = [int(slot) for slot in re.findall(r"\{\"\w+\", Form::\w+, \d+, \w+, -?\d+, (\d+)\}", source)]
        assert len(slots) > 2 and slots[: max(slots)] == list(range(1, max(slots) + 1)) and f"}}}}, {max(slots) + 1}}}," in source
        assert f'{{"uses", Form::Many, {numbers["REF"]["T_REF_uses"]}}}' in source
        assert f'{{"used_by", Form::Inverse, {numbers["INVERSE"]["T_INVERSE_used_by"]}}}' in source
        assert '{"t.item", -1, "t:item", ' in source and '{"t.special", 0, "t:special", ' in source
        assert "{p}" not in source

    def test_every_call_of_the_runtime_is_a_function_of_the_c_layer(self, model):
        header = CLayer(model, "t").files()["t.h"]
        assert [of for _, of in PyFace.CALLS if f" t_{of}(" not in header and f"*t_{of}(" not in header] == []

    def test_the_types_are_python_and_name_each_kinds_members(self, model):
        classes = {n.name: n for n in ast.parse(face(model).types()).body if isinstance(n, ast.ClassDef)}
        assert {"Store", "Entity", "Refs", "Finding", "item", "special"} <= set(classes)
        assert ast.unparse(classes["special"].bases[0]) == "item"
        assert {"note", "uses", "used_by"} <= {n.name for n in classes["item"].body}

    def test_the_types_hold_for_a_kind_called_enum_and_an_attribute_called_name(self, small):
        given(small, ("name", "text"))["domains"][0]["entities"][1]["name"] = "enum"
        types = face(small).types()
        compile(types, "t.pyi", "exec")  # no parameter twice
        imported = {a.asname for n in ast.parse(types).body if isinstance(n, ast.ImportFrom) for a in n.names}
        assert "class enum_(item):" in types and "class status(str, _Enum):" in types and all(i.startswith("_") for i in imported)

    def test_a_name_a_member_hides_is_read_by_its_alias(self, small):
        domain = small["domains"][0]
        given(small, ("str", "int"), ("list", "text"), ("Store", "text"))
        domain["enums"].append({"name": "bytes", "values": ["a"]})
        domain["entities"][1]["attributes"] = [{"name": "item", "type": {"enum": "bytes"}, "optional": True, "rules": []}]
        types = face(small).types()
        compile(types, "t.pyi", "exec")
        for line in ("from builtins import str as _b_str", "from builtins import list as _b_list", "from builtins import bytes as _b_bytes",
                     "_t_item: _TypeAlias = item", "_t_status: _TypeAlias = status", "class bytes(_b_str, _Enum):",
                     "    def status(self) -> _t_status: ...", "    def used_by(self) -> tuple[_t_item, ...]: ...", "    def item(self) -> bytes | None: ...",
                     "    def str(self) -> int | None: ..."):
            assert line + "\n" in types, line

    def test_a_value_crosses_by_its_type_and_a_collection_is_read_as_what_cannot_be_changed(self, small):
        made = face(given(small, ("on", "date"), ("mass", "quantity<kg>"), ("parts", "list<map<text, int>>"), ("marks", "set<text>"), ("held", "map<text, float>")))
        kind = made.model.order[0]
        by = {a.name: a for a in kind.own_attributes}
        assert {n: (made.form(by[n]), made.value(by[n], False), made.value(by[n], True)) for n in ("on", "mass", "parts", "marks", "held")} == {
            "on": ("Text", "str", "str"), "mass": ("Float", "float", "float"),
            "parts": ("List", "tuple[_Mapping[str, int], ...]", "list[_Mapping[str, int]] | tuple[_Mapping[str, int], ...]"),
            "marks": ("Set", "frozenset[str]", "_Iterable[str]"), "held": ("Map", "_Mapping[str, float]", "_Mapping[str, float]")}

    def test_a_collection_of_an_enums_values_is_read_as_the_enum_and_takes_their_texts_too(self, small):
        made = face(given(small, ("marks", "set<status>"), ("route", "list<status>")))
        by = {a.name: a for a in made.model.order[0].own_attributes}
        assert [(made.value(by[n], False), made.value(by[n], True)) for n in ("marks", "route")] == [
            ("frozenset[_t_status]", "_Iterable[_t_status | str]"), ("tuple[_t_status, ...]", "list[_t_status] | list[str] | tuple[_t_status | str, ...]")]

    @pytest.mark.parametrize("module", ["", "my-shop", "9lives", "class"])
    def test_a_name_no_module_can_be_imported_by_is_refused(self, model, module):
        with pytest.raises(ValueError, match="no name a Python module"):
            face(model, module)
