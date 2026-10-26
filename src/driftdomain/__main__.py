"""python -m driftdomain generate <design> --config driftdomain.toml --out <dir>"""
from __future__ import annotations

import argparse
import tomllib
from pathlib import Path

from driftdomain.binding import Binding
from driftdomain.cpp import CppModel
from driftdomain.domain import export, load


def main(argv: list[str] | None = None) -> int:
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
    model = CppModel(domain, mod["namespace"], cfg.get("enum_aliases", {}), properties)
    binding = Binding(domain, model, mod["name"], cfg.get("python", {}).get("enums", {}), properties)
    args.out.mkdir(parents=True, exist_ok=True)
    for name, text in (("model.hpp", model.header()), ("model.cpp", model.source()), ("bindings.cpp", binding.source())):
        path = args.out / name
        if not path.exists() or path.read_text(encoding="utf-8") != text:  # untouched files keep their time stamp
            path.write_text(text, encoding="utf-8")
    print(f"driftdomain: {len(domain.classes)} classes, {len(domain.enums)} enums -> {args.out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
