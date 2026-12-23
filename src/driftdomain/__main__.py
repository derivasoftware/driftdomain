"""python -m driftdomain generate <design> --config driftdomain.toml --out <dir>"""
from __future__ import annotations

import argparse
import tomllib
from pathlib import Path

from driftdomain.binding import Binding
from driftdomain.capi import CApi
from driftdomain.cpp import CppModel
from driftdomain.domain import export, load
from driftdomain.streams import Streams


def main(argv: list[str] | None = None) -> int:
    Streams.utf8()
    ap = argparse.ArgumentParser(prog="driftdomain")
    sub = ap.add_subparsers(dest="cmd", required=True)
    g = sub.add_parser("generate", help="write model.hpp, model.cpp and bindings.cpp from a DriftSpec domain")
    g.add_argument("design", type=Path)
    g.add_argument("--config", type=Path, required=True)
    g.add_argument("--out", type=Path, required=True)
    args = ap.parse_args(argv)

    cfg = tomllib.loads(args.config.read_text(encoding="utf-8"))
    mod = cfg["module"]
    domain = load(export(args.design), mod["domain"])
    properties = cfg.get("python", {}).get("properties", {})
    py_cfg = cfg.get("python", {})
    model = CppModel(domain, mod["namespace"], cfg.get("enum_aliases", {}), properties, cfg.get("hooks", {}), py_cfg.get("functions", {}))
    enums = cfg.get("python", {}).get("enums", {})
    backend = mod.get("backend", "capi")
    if backend == "capi":  # the CPython C API, written out: no binding library
        face = ("module.cpp", CApi(domain, model, mod["name"], enums, properties, py_cfg.get("computed", {}), py_cfg.get("functions", {})).source())
    else:  # nanobind (the first spike)
        face = ("bindings.cpp", Binding(domain, model, mod["name"], enums, properties).source())
    args.out.mkdir(parents=True, exist_ok=True)
    for name, text in (("model.hpp", model.header()), ("model.cpp", model.source()), face):
        path = args.out / name
        if not path.exists() or path.read_text(encoding="utf-8") != text:  # untouched files keep their time stamp
            path.write_text(text, encoding="utf-8")
    print(f"driftdomain ({backend}): {len(domain.classes)} classes, {len(domain.enums)} enums -> {args.out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
