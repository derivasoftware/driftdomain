import pytest
from programs import program

from driftdomain.ir.formatter import Formatter

__covers__ = (Formatter,)


def script(tmp_path, code: str) -> str:
    return program(tmp_path / "fake-clang-format", f"import sys\n{code}\n")


class TestFormatter:
    def test_without_a_clang_format_the_text_is_kept(self):
        assert Formatter(None, None).format("int  x;\n", "a.cpp") == "int  x;\n"

    def test_a_file_that_is_not_cpp_is_kept(self, tmp_path):
        assert Formatter(script(tmp_path, "print('changed')"), None).format("x", "a.json") == "x"

    def test_a_cpp_file_is_what_clang_format_gives_for_its_name_and_style(self, tmp_path):
        fake = script(tmp_path, 'print(sys.argv[1], sys.argv[2]); print(sys.stdin.read(), end="")')
        out = Formatter(fake, tmp_path / ".clang-format").format("int x;\n", "dd_store.cpp")
        assert out == f"--assume-filename=dd_store.cpp --style=file:{tmp_path / '.clang-format'}\nint x;\n"

    def test_a_refusal_of_clang_format_is_an_error(self, tmp_path):
        with pytest.raises(RuntimeError, match="clang-format refused a.hpp: bad style"):
            Formatter(script(tmp_path, "sys.exit('bad style')"), None).format("x", "a.hpp")
