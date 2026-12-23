#!/usr/bin/env bash
# The wheels, built and used as their users do (DS-1391): GitHub's job on Linux and Windows and GitLab's jobs run these same
# steps, so one that dd no longer takes fails in the merge request and not first on GitHub.
#   ci/wheels.sh build               dd's wheel, in dist/
#   ci/wheels.sh installed           that wheel alone in a new venv, whose dd decides the shop's design
#   ci/wheels.sh shop [pytest's...]  the shop's wheel built with it, installed alone and used; both wheels in out/
#   ci/wheels.sh used                the shop's wheel alone in a new venv of $PYTHON, where it finds what its data breaks
# PYTHON is the Python that makes the venvs (python when unset); RUNNER_JOBS, how many processes compile.
set -euo pipefail
cd "$(dirname "$0")/.."
PYTHON=${PYTHON:-python}
export PYTHONWARNDEFAULTENCODING=1  # what the tests do with a text in the system's encoding is pyproject.toml's (DS-1391)
if [ -n "${RUNNER_JOBS:-}" ]; then export CMAKE_BUILD_PARALLEL_LEVEL=$RUNNER_JOBS; fi

# A new venv in that folder.
venv() { rm -rf "$1" && "$PYTHON" -m venv "$1"; }
# Where a venv keeps its commands: Windows' has them in Scripts.
bin() { if [ -d "$1/Scripts" ]; then echo "$1/Scripts"; else echo "$1/bin"; fi; }

build() {
  rm -rf dist && venv .wheel
  "$(bin .wheel)/python" -m pip install -q build
  "$(bin .wheel)/python" -m build --wheel
  ls -l dist
}

installed() {
  venv .domain-wheel
  "$(bin .domain-wheel)/python" -m pip install -q pytest dist/driftdomain-*.whl
  "$(bin .domain-wheel)/driftdomain" check tests/fixtures/capi/shop/shop.dd
}

# As its author builds it, with the compiler CMake picks (Visual Studio on Windows), and as its user meets it, far from
# the checkout. A test that skips fails.
shop() {
  local temp=${RUNNER_TEMP:-${TMPDIR:-/tmp}}
  away=$(mktemp -d "${temp//\\//}/wheels.XXXXXX")  # GitHub writes Windows' with backslashes
  trap 'rm -rf "$away" || true' EXIT
  "$(bin .domain-wheel)/python" -m pytest -q -rs tests/integration/wheel --basetemp="$away/tests" "$@" | tee "$away/tests.log"
  if grep -q skipped "$away/tests.log"; then echo "wheels: a test skipped"; exit 1; fi
  rm -rf out && mkdir out && cp dist/driftdomain-*.whl out/
  find "$away/tests" -path '*/wheels/dd_shop-*.whl' -exec cp {} out/ \;
  ls -l out
  [ "$(ls out | wc -l)" = 2 ]
}

# The wheel says what its data breaks: dd check, which decides the design, takes no data.
used() {
  venv .used
  "$(bin .used)/python" --version
  "$(bin .used)/python" -m pip install -q --no-index out/dd_shop-*.whl
  "$(bin .used)/python" -I tests/integration/wheel/shop_program.py tests/fixtures/capi/shop/shop.instances.json > .used/said.json
  grep -q E-ORDER-NO-CUSTOMER .used/said.json
}

case "${1:-}" in
  build | installed | shop | used) "$@" ;;
  *) echo "usage: ci/wheels.sh build | installed | shop [pytest's arguments] | used" >&2; exit 2 ;;
esac
