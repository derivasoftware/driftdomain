import pytest

from driftdomain.ir.attribute import Attribute
from driftdomain.ir.parsers import Parsers

__covers__ = (Parsers,)


class TestParsers:
    def test_one_parse_function_per_type(self):
        p = Parsers()
        a = p.parser(Attribute("a", "text", False, None, False, None, ""))
        b = p.parser(Attribute("b", "date", False, None, False, None, ""))
        c = p.parser(Attribute("c", "text", False, None, False, None, ""))
        assert (a, b, c) == ("parse_0", "parse_1", "parse_0")

    def test_a_list_parses_its_elements_with_their_own_function(self):
        p = Parsers()
        assert p.parser(Attribute("l", "list<int>", False, None, False, None, "")) == "parse_1"
        assert "if (!parse_0(e, v)) return false;" in p.code() and "j.is_number_integer()" in p.code()

    def test_an_enum_reads_its_values_by_their_names(self, model):
        p = Parsers()
        p.parser(model.attribute("t:item", "status"))
        assert 'if (s == "approved") { out = ::t::Status::approved; return true; }' in p.code()

    def test_a_type_with_no_parser_is_refused(self):
        with pytest.raises(ValueError, match="no parser for names"):
            Parsers().parser(Attribute("n", "names", False, None, False, None, ""))
