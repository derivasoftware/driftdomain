"""The wheel of a domain, from the domain to the program that uses it (DS-1365): the shop is built by a project that has
driftdomain as pip installs it, its wheel is installed alone in a new venv, and a program there finds what dd check
finds. The domain-wheel CI job runs it with the driftdomain wheel of its pipeline; with driftdomain not installed from a
wheel it skips saying so."""
import json
import os
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

import pytest

Installed = pytest.importorskip("driftdomain.installed", reason="driftdomain is not installed").Installed

ROOT = Path(__file__).resolve().parents[3]
SHOP = ROOT / "tests" / "fixtures" / "capi" / "shop"


def run(*command, cwd, **env):
    """What a command writes; with neither the checkout's nor the caller's Python paths in sight."""
    clean = {k: v for k, v in os.environ.items() if not k.startswith("PYTHON") and k != "VIRTUAL_ENV"}
    done = subprocess.run([str(c) for c in command], cwd=cwd, env={**clean, **env}, capture_output=True, text=True)
    assert done.returncode == 0, f"{command}\n{done.stdout[-3000:]}\n{done.stderr[-3000:]}"
    return done.stdout


@pytest.fixture(scope="module")
def installed():
    installed = Installed()
    if not installed.wheel():
        pytest.skip(f"driftdomain at {installed.package} is not installed from its wheel (no BUILD_INFO)")
    return installed


def configured(installed, project, build):
    return ["cmake", "-S", project, "-B", build, f"-Ddriftdomain_DIR={installed.cmake()}", f"-DPython3_EXECUTABLE={sys.executable}"]


@pytest.fixture(scope="module")
def build(installed, tmp_path_factory) -> Path:
    """The build of the shop's wheel, in a folder that is no part of the checkout."""
    away = tmp_path_factory.mktemp("shop")
    project = shutil.copytree(SHOP, away / "project")
    run(*configured(installed, project, away / "build"), "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON", cwd=away)
    run("cmake", "--build", away / "build", "--target", "shop_wheel", "--parallel", os.environ.get("RUNNER_JOBS", "2"), cwd=away)
    return away / "build"


@pytest.fixture(scope="module")
def wheel(build) -> Path:
    made = list((build / "wheels").iterdir())
    assert [m.name for m in made] == ["dd_shop-0.1.0-cp310-abi3-linux_x86_64.whl"]
    return made[0]


@pytest.fixture(scope="module")
def alone(wheel, tmp_path_factory) -> Path:
    """The Python of a new venv that has the wheel and nothing else."""
    away = tmp_path_factory.mktemp("alone")
    run(sys.executable, "-m", "venv", away / "venv", cwd=away)
    python = away / "venv" / "bin" / "python"
    run(python, "-m", "pip", "install", "--no-index", "--disable-pip-version-check", wheel, cwd=away)
    assert [d["name"] for d in json.loads(run(python, "-m", "pip", "list", "--format", "json", "--disable-pip-version-check", cwd=away))
            if d["name"] != "pip"] in (["dd-shop"], ["dd-shop", "setuptools"])
    return python


class TestDomainWheel:
    def test_a_program_with_the_wheel_alone_finds_what_dd_check_finds(self, installed, alone, tmp_path):
        for f in (SHOP / "shop.instances.json", Path(__file__).with_name("shop_program.py")):
            shutil.copy(f, tmp_path)
        said = json.loads(run(alone, "-I", "shop_program.py", "shop.instances.json", cwd=tmp_path))
        assert Path(said["module"]).is_relative_to(alone.parents[1])
        checked = subprocess.run([installed.dd(), "check", SHOP / "shop.dd", SHOP / "shop.instances.json"], capture_output=True, text=True).stdout
        assert said["document"] == checked and "E-ORDER-NO-CUSTOMER" in checked
        # made in Python, the two values of another type were refused as they were written, and the rest finds the same;
        # in another order, as dd check's is by file and line and what is made here has none
        assert sorted(said["refused"]) == ["bo", "loose"]
        types = [f for f in said["found"]["loaded"] if f[0] in ("E-ATTR-TYPE", "E-ATTR-UNKNOWN")]
        assert len(types) == 2 and sorted(said["found"]["made"]) == sorted(f for f in said["found"]["loaded"] if f not in types)

    def test_the_wheel_carries_its_types_and_notices_and_needs_no_cpp_library(self, wheel, alone, tmp_path):
        with zipfile.ZipFile(wheel) as held:
            names = held.namelist()
            held.extract("shop/__init__.abi3.so", tmp_path)
        info = "dd_shop-0.1.0.dist-info"
        assert names == ["shop/__init__.abi3.so", "shop/__init__.pyi", "shop/py.typed", f"{info}/METADATA", f"{info}/WHEEL",
                         f"{info}/licenses/THIRD_PARTY_NOTICES.md", f"{info}/RECORD"]
        needs = run("ldd", tmp_path / "shop" / "__init__.abi3.so", cwd=tmp_path)
        assert "libstdc++" not in needs and "libpython" not in needs and "libgcc_s" not in needs
        assert run(alone, "-I", "-c", "import importlib.metadata as m; print(m.version('dd-shop'))", cwd=tmp_path) == "0.1.0\n"

    def test_a_project_with_driftdomain_installed_builds_with_what_its_wheel_ships_and_no_checkout(self, installed, build):
        cache = (build / "CMakeCache.txt").read_text(encoding="utf-8")
        assert f"DRIFTDOMAIN_DD:FILEPATH={installed.dd()}\n" in cache
        assert (build / "shop_generated" / "dd_store.cpp").read_text(encoding="utf-8").startswith(f"// Generated by driftdomain {installed.version()} ")
        compiled = (build / "compile_commands.json").read_text(encoding="utf-8")
        assert str(installed.runtime_include()) in compiled.replace("/cmake/..", "")
        assert not [text for text in (cache, compiled) if f"{ROOT}/src" in text or f"{ROOT}/runtime" in text or f"{ROOT}/cmake" in text]

    @pytest.mark.parametrize("wrong, why", [
        ('driftdomain_generate(shop DD "${CMAKE_CURRENT_SOURCE_DIR}/shop.dd")\ndriftdomain_wheel(shop VERSION 1.0)', "shop has no Python module"),
        ('driftdomain_generate(shop DD "${CMAKE_CURRENT_SOURCE_DIR}/shop.dd" PYTHON shop)\ndriftdomain_wheel(shop)', "give VERSION <version>")])
    def test_a_wheel_with_no_module_or_no_version_is_refused(self, installed, tmp_path, wrong, why):
        shutil.copy(SHOP / "shop.dd", tmp_path)
        (tmp_path / "CMakeLists.txt").write_text(f"cmake_minimum_required(VERSION 3.24)\nproject(shop LANGUAGES CXX)\nfind_package(driftdomain REQUIRED)\n{wrong}\n")
        done = subprocess.run([str(c) for c in configured(installed, tmp_path, tmp_path / "build")], capture_output=True, text=True)
        assert done.returncode != 0 and why in " ".join(done.stderr.split())
