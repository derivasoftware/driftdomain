"""The wheel of a domain, from the domain to the program that uses it (DS-1365): the shop is built by a project that has
driftdomain as pip installs it, its wheel is installed alone in a new venv, and a program there finds what dd check
finds. The domain-wheel CI job runs it with the driftdomain wheel of its pipeline; with driftdomain not installed from a
wheel it skips saying so."""
import json
import os
import re
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

import pytest

Installed = pytest.importorskip("driftdomain.installed", reason="driftdomain is not installed").Installed

WINDOWS = sys.platform == "win32"
MODULE, PLATFORM = ("__init__.pyd", "win_amd64") if WINDOWS else ("__init__.abi3.so", "linux_x86_64")
ROOT = Path(__file__).resolve().parents[3]
SHOP = ROOT / "tests" / "fixtures" / "capi" / "shop"


def run(*command, cwd, **env):
    """What a command writes; with neither the checkout's nor the caller's Python paths in sight."""
    clean = {k: v for k, v in os.environ.items() if not k.startswith("PYTHON") and k != "VIRTUAL_ENV"}
    done = subprocess.run([str(c) for c in command], cwd=cwd, env={**clean, **env}, capture_output=True, encoding="utf-8", errors="replace")
    assert done.returncode == 0, f"{command}\n{done.stdout[-3000:]}\n{done.stderr[-3000:]}"
    return done.stdout


@pytest.fixture(scope="module")
def installed():
    installed = Installed()
    if not installed.wheel():
        pytest.skip(f"driftdomain at {installed.package} is not installed from its wheel (no BUILD_INFO)")
    return installed


def configured(installed, project, build):
    return ["cmake", "-S", project, "-B", build, f"-Ddriftdomain_DIR={installed.cmake().as_posix()}", f"-DPython3_EXECUTABLE={sys.executable}"]


@pytest.fixture(scope="module")
def build(installed, tmp_path_factory) -> Path:
    """The build of the shop's wheel, in a folder that is no part of the checkout."""
    away = tmp_path_factory.mktemp("shop")
    project = shutil.copytree(SHOP, away / "project")
    run(*configured(installed, project, away / "build"), "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON", cwd=away)
    run("cmake", "--build", away / "build", "--target", "shop_wheel", "--config", "Release", "--parallel", os.environ.get("RUNNER_JOBS", "2"), cwd=away)
    return away / "build"


@pytest.fixture(scope="module")
def wheel(build) -> Path:
    made = list((build / "wheels").iterdir())
    assert [m.name for m in made] == [f"dd_shop-0.1.0-cp310-abi3-{PLATFORM}.whl"]
    return made[0]


@pytest.fixture(scope="module")
def alone(wheel, tmp_path_factory) -> Path:
    """The Python of a new venv that has the wheel and nothing else."""
    away = tmp_path_factory.mktemp("alone")
    run(sys.executable, "-m", "venv", away / "venv", cwd=away)
    python = away / "venv" / ("Scripts/python.exe" if WINDOWS else "bin/python")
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
        checked = subprocess.run([installed.dd(), "check", SHOP / "shop.dd", SHOP / "shop.instances.json"], capture_output=True).stdout.decode()
        assert said["document"] == checked and "E-ORDER-NO-CUSTOMER" in checked
        # made in Python, the two values of another type were refused as they were written, and the rest finds the same;
        # in another order, as dd check's is by file and line and what is made here has none
        assert sorted(said["refused"]) == ["bo", "loose"]
        types = [f for f in said["found"]["loaded"] if f[0] in ("E-ATTR-TYPE", "E-ATTR-UNKNOWN")]
        assert len(types) == 2 and sorted(said["found"]["made"]) == sorted(f for f in said["found"]["loaded"] if f not in types)

    def test_dd_live_shows_what_the_installed_wheel_finds_and_says_when_the_domain_is_another(self, installed, alone, tmp_path):
        folder = tmp_path / "shop"
        folder.mkdir()
        shutil.copy(SHOP / "shop.dd", folder)
        (folder / "data.dd").write_text("shop:item loose { price: 2 }\nshop:order empty { total: 3 }\n", encoding="utf-8")
        site = next(p for p in alone.parents[1].rglob("site-packages") if (p / "shop").is_dir())
        ask = ("import json, sys\nfrom driftdomain import live\nw = live.Workspace(live.read(sys.argv[1]))\nm = w.model()\n"
               "print(json.dumps([[f.code for f in w.report().findings], {e.name: e.decided for e in m.entities.values() if e.kind == 'diagnostic'}]))")
        findings, decided = json.loads(run(sys.executable, "-c", ask, folder, cwd=tmp_path, PYTHONPATH=str(site)))
        checked = subprocess.run([installed.dd(), "check", folder / "shop.dd", folder / "data.dd"], capture_output=True).stdout
        assert findings == [f["code"] for f in json.loads(checked)["findings"]] and "E-ORDER-NO-CUSTOMER" in findings
        assert decided and all(decided.values())
        text = (folder / "shop.dd").read_text(encoding="utf-8")
        (folder / "shop.dd").write_text(text.replace("open, paid", "open, paid, lost"), encoding="utf-8")
        findings, decided = json.loads(run(sys.executable, "-c", ask, folder, cwd=tmp_path, PYTHONPATH=str(site)))
        assert findings == ["wheel-other"] and not any(decided.values())

    def test_the_wheel_carries_its_types_and_notices_and_needs_no_cpp_library(self, wheel, alone, tmp_path):
        with zipfile.ZipFile(wheel) as held:
            names = held.namelist()
            module = Path(held.extract(f"shop/{MODULE}", tmp_path))
        info = "dd_shop-0.1.0.dist-info"
        assert names == [f"shop/{MODULE}", "shop/__init__.pyi", "shop/py.typed", f"{info}/METADATA", f"{info}/WHEEL",
                         f"{info}/licenses/THIRD_PARTY_NOTICES.md", f"{info}/RECORD"]
        if WINDOWS:  # the libraries it loads are named in it; Python's is the one of every CPython 3
            needs = {name.lower() for name in re.findall(rb"[\w.-]+\.dll", module.read_bytes(), re.IGNORECASE)}
            assert b"python3.dll" in needs and not [n for n in needs if n.startswith((b"msvcp", b"vcruntime", b"python31"))]
        else:
            needs = run("ldd", module, cwd=tmp_path)
            assert "libstdc++" not in needs and "libpython" not in needs and "libgcc_s" not in needs
        assert run(alone, "-I", "-c", "import importlib.metadata as m; print(m.version('dd-shop'))", cwd=tmp_path) .strip() == "0.1.0"

    def test_a_project_with_driftdomain_installed_builds_with_what_its_wheel_ships_and_no_checkout(self, installed, build):
        cache = (build / "CMakeCache.txt").read_text(encoding="utf-8")
        assert f"DRIFTDOMAIN_DD:FILEPATH={installed.dd().as_posix()}\n" in cache
        assert (build / "shop_generated" / "dd_store.cpp").read_text(encoding="utf-8").startswith(f"// Generated by driftdomain {installed.version()} ")
        # Visual Studio, CMake's choice on Windows, says how it compiles in its project
        commands = build / "compile_commands.json"
        compiled = (commands if commands.exists() else build / "shop.vcxproj").read_text(encoding="utf-8").replace("\\\\", "/").replace("\\", "/")
        assert installed.runtime_include().as_posix() in compiled
        assert not [text for text in (cache, compiled) for f in ("src", "runtime", "cmake") if f"{ROOT.as_posix()}/{f}" in text]

    def test_the_guides_domain_is_built_and_its_program_says_what_the_guide_says(self, installed, tmp_path):
        guide = (ROOT / "docs" / "windows.md").read_text(encoding="utf-8")
        written = dict(re.findall(r"^`([\w.]+)`[^\n]*:\n\n```\w*\n(.*?)^```", guide, re.MULTILINE | re.DOTALL))
        assert sorted(written) == ["CMakeLists.txt", "tasks.dd", "try.py"]
        for name, text in written.items():
            (tmp_path / name).write_text(text, encoding="utf-8")
        run(*configured(installed, tmp_path, tmp_path / "build"), "-DCMAKE_BUILD_TYPE=Release", cwd=tmp_path)
        run("cmake", "--build", tmp_path / "build", "--config", "Release", "--target", "tasks_wheel", "--parallel", os.environ.get("RUNNER_JOBS", "2"), cwd=tmp_path)
        made, = (tmp_path / "build" / "wheels").iterdir()
        run(sys.executable, "-m", "pip", "install", "--no-index", "--disable-pip-version-check", "--target", tmp_path / "there", made, cwd=tmp_path)
        said = run(sys.executable, "try.py", cwd=tmp_path, PYTHONPATH=str(tmp_path / "there"))
        assert "E-TASK-DONE-EARLY" in said and f"```\n{said}```" in guide

    @pytest.mark.parametrize("wrong, why", [
        ('driftdomain_generate(shop DD "${CMAKE_CURRENT_SOURCE_DIR}/shop.dd")\ndriftdomain_wheel(shop VERSION 1.0)', "shop has no Python module"),
        ('driftdomain_generate(shop DD "${CMAKE_CURRENT_SOURCE_DIR}/shop.dd" PYTHON shop)\ndriftdomain_wheel(shop)', "give VERSION <version>")])
    def test_a_wheel_with_no_module_or_no_version_is_refused(self, installed, tmp_path, wrong, why):
        shutil.copy(SHOP / "shop.dd", tmp_path)
        (tmp_path / "CMakeLists.txt").write_text(f"cmake_minimum_required(VERSION 3.24)\nproject(shop LANGUAGES CXX)\nfind_package(driftdomain REQUIRED)\n{wrong}\n")
        done = subprocess.run([str(c) for c in configured(installed, tmp_path, tmp_path / "build")], capture_output=True, text=True)
        assert done.returncode != 0 and why in " ".join(done.stderr.split())
