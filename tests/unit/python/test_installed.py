import json
from pathlib import Path

from driftdomain.installed import Installed

__covers__ = (Installed,)


class TestInstalled:
    @staticmethod
    def wheel(tmp_path: Path) -> Path:
        package = tmp_path / "driftdomain"
        (package / "bin").mkdir(parents=True)
        (package / "BUILD_INFO").write_text("0.1.14\n0123456789abcdef\n", encoding="utf-8")
        return package

    def test_a_wheel_finds_its_files_in_the_package_and_reads_its_version_and_revision_from_build_info(self, tmp_path):
        package = self.wheel(tmp_path)
        installed = Installed(package)
        assert installed.wheel()
        assert installed.dd() == package / "bin" / "dd" and installed.domains() == package / "domains"
        assert installed.mappings() == package / "mappings" and installed.style_file() == package / "clang-format"
        assert installed.runtime_include() == package / "runtime" / "include"
        assert (installed.version(), installed.revision()) == ("0.1.14", "0123456789abcdef")

    def test_a_checkout_finds_its_files_at_its_root_and_its_version_in_version_json(self, tmp_path):
        package = tmp_path / "src" / "driftdomain"
        package.mkdir(parents=True)
        (tmp_path / "version.json").write_text(json.dumps({"version": "0.1.14"}), encoding="utf-8")
        installed = Installed(package)
        assert not installed.wheel()
        assert installed.dd() == tmp_path / "build" / "dd" and installed.domains() == tmp_path / "domains"
        assert installed.style_file() == tmp_path / ".clang-format"
        assert installed.runtime_include() == tmp_path / "runtime" / "include"
        assert (installed.version(), installed.revision()) == ("0.1.14", None)

    def test_a_checkout_without_version_json_is_unknown(self, tmp_path):
        package = tmp_path / "src" / "driftdomain"
        package.mkdir(parents=True)
        assert Installed(package).version() == "unknown"
