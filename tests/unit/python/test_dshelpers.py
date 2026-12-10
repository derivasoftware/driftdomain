"""DsHelpers (DS-1033): the private static members beside a generated class's checks, only those used."""
from driftdomain.ir.dshelpers import DsHelpers

__covers__ = (DsHelpers,)


class TestDsHelpers:
    def test_only_the_helpers_used_are_written_in_the_tables_order(self):
        h = DsHelpers({"stem", "pieces", "regex"})
        assert h.used == ["pieces", "stem"]
        assert h.declarations().index("pieces(") < h.declarations().index("stem(")
        assert h.definitions("C").startswith("\nstd::size_t C::pieces(") and "\nstd::string C::stem(std::string t) {\n" in h.definitions("C")
        assert h.headers() == ["cstddef", "string"]

    def test_nothing_used_writes_nothing(self):
        h = DsHelpers(set())
        assert (h.declarations(), h.definitions("C"), h.headers()) == ("", "", [])
