import pytest

from driftdomain.ir.attribute import Attribute
from driftdomain.ir.enumeration import Enumeration
from driftdomain.ir.tstypes import TsTypes

__covers__ = (TsTypes,)

COLOUR = Enumeration("t", "colour", ["red"])


def attribute(text, enum=None):
    return Attribute("a", text, True, None, False, enum, "t:item", inner_enums={"colour": COLOUR})


class TestTsTypes:
    @pytest.mark.parametrize(("text", "gives", "takes", "crossing"), [
        ("text", "string", "string", "dd.plain"),
        ("date", "string", "string", "dd.plain"),
        ("bool", "boolean", "boolean", "dd.plain"),
        ("int", "number", "number", "dd.int"),
        ("quantity<eur>", "number", "number", "dd.plain"),
        ("list<text>", "readonly string[]", "dd.Items<string>", "dd.list(dd.plain)"),
        ("set<colour>", "dd.Values<Colour>", "dd.Items<Colour>", "dd.set(dd.plain)"),
        ("map<text, int>", "{ readonly [key: string]: number }", "{ readonly [key: string]: number }", "dd.map(dd.int)"),
        ("list<list<int>>", "readonly (readonly number[])[]", "dd.Items<dd.Items<number>>", "dd.list(dd.list(dd.int))"),
        ("list<map<text, list<int>>>", "readonly { readonly [key: string]: readonly number[] }[]",
         "dd.Items<{ readonly [key: string]: dd.Items<number> }>", "dd.list(dd.map(dd.list(dd.int)))"),
    ])
    def test_a_type_as_it_is_given_as_it_is_taken_and_how_it_crosses(self, text, gives, takes, crossing):
        a = attribute(text)
        assert [TsTypes(lambda e: e.type_name, given).attribute(a) for given in (True, False)] == [gives, takes]
        assert TsTypes.crossing(a) == crossing

    def test_an_enum_is_its_exported_name(self):
        a = attribute({"enum": "colour"}, COLOUR)
        assert (TsTypes(lambda e: "UColour", True).attribute(a), TsTypes.crossing(a)) == ("UColour", "dd.plain")

    @pytest.mark.parametrize("text", ["map<int, text>", "thing", "list<thing>"])
    def test_a_type_the_face_cannot_give_is_refused(self, text):
        with pytest.raises(ValueError, match="no TypeScript type for"):
            TsTypes.crossing(attribute(text))
