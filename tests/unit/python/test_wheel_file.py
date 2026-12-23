import base64
import hashlib
import zipfile

import pytest

from driftdomain.wheel import DomainWheel

__covers__ = (DomainWheel,)


@pytest.fixture
def built(tmp_path):
    """A module's two files and a notice, which no wheel reads."""
    for name, text in (("shop.abi3.so", "compiled"), ("shop.pyi", "class Store: ...\n"), ("NOTICES.md", "MIT\n")):
        (tmp_path / name).write_text(text, newline="\n", encoding="utf-8")
    return tmp_path


class TestDomainWheel:
    def test_the_file_is_named_as_pip_reads_it(self):
        assert DomainWheel("dd-Shop.eu", "1.2.0", "shop", platform="linux-x86_64").file_name() == "dd_shop_eu-1.2.0-cp310-abi3-linux_x86_64.whl"
        assert DomainWheel("shop", "1", "shop", platform="macosx-11.0-arm64").file_name() == "shop-1-cp310-abi3-macosx_11_0_arm64.whl"

    def test_the_module_is_a_typed_package_and_every_file_is_listed_with_its_digest(self, built):
        path = DomainWheel("dd-shop", "0.1.0", "shop", "A shop", "linux-x86_64").write(
            built / "shop.abi3.so", built / "shop.pyi", built / "out", [built / "NOTICES.md"])
        with zipfile.ZipFile(path) as wheel:
            files = {i.filename: wheel.read(i) for i in wheel.infolist()}
            assert wheel.getinfo("shop/__init__.abi3.so").external_attr >> 16 & 0o111
        info = "dd_shop-0.1.0.dist-info"
        assert list(files) == ["shop/__init__.abi3.so", "shop/__init__.pyi", "shop/py.typed", f"{info}/METADATA", f"{info}/WHEEL",
                               f"{info}/licenses/NOTICES.md", f"{info}/RECORD"]
        listed = [line.split(",") for line in files[f"{info}/RECORD"].decode().splitlines()]
        assert listed.pop() == [f"{info}/RECORD", "", ""]
        assert listed == [[n, "sha256=" + base64.urlsafe_b64encode(hashlib.sha256(d).digest()).rstrip(b"=").decode(), str(len(d))]
                          for n, d in files.items() if not n.endswith("RECORD")]
        assert "Name: dd-shop\nVersion: 0.1.0\nSummary: A shop\nRequires-Python: >=3.10\n" in files[f"{info}/METADATA"].decode()
        assert "Root-Is-Purelib: false\nTag: cp310-abi3-linux_x86_64\n" in files[f"{info}/WHEEL"].decode()

    def test_a_module_of_windows_is_the_package_python_loads_there(self, built):
        module = (built / "shop.abi3.so").rename(built / "shop.pyd")
        path = DomainWheel("shop", "0.1.0", "shop", platform="win-amd64").write(module, built / "shop.pyi", built / "out")
        assert path.name == "shop-0.1.0-cp310-abi3-win_amd64.whl"
        with zipfile.ZipFile(path) as wheel:
            assert wheel.namelist()[0] == "shop/__init__.pyd" and wheel.read("shop/__init__.pyd") == b"compiled"

    def test_the_same_files_give_the_same_bytes_and_nothing_half_written_is_left(self, built):
        args = ["--module", "shop", "--version", "0.1.0", "--out", str(built / "out")]
        said = []
        for _ in range(2):
            assert DomainWheel.main([str(built / "shop.abi3.so"), str(built / "shop.pyi"), *args]) == 0
            made, = (built / "out").iterdir()
            said.append(made.read_bytes())
        assert said[0] == said[1]

    @pytest.mark.parametrize("name, version, summary, why", [
        ("-shop", "1.0", "", "no name"), ("my shop", "1.0", "", "no name"), ("shop", "v1", "", "no version"),
        ("shop", "1.0-beta", "", "no version"), ("shop", "1.0", "a\nRequires-Dist: x", "one line")])
    def test_what_pip_would_not_take_is_refused(self, name, version, summary, why):
        with pytest.raises(ValueError, match=why):
            DomainWheel(name, version, "shop", summary)

    def test_two_notices_of_one_name_are_refused(self, built):
        with pytest.raises(ValueError, match="two notices are called NOTICES.md"):
            DomainWheel("shop", "1.0", "shop").write(built / "shop.abi3.so", built / "shop.pyi", built / "out", [built / "NOTICES.md"] * 2)
