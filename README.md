# driftdomain

A typed domain written in DriftSpec, generated as pure C++ with a Python face that
behaves like the Pydantic models a Python code base already uses.

- `src/driftdomain/`: the generator (`python -m driftdomain generate <design> --config driftdomain.toml --out <dir>`),
  reading the domain from `ds export`: `dataclass` and `enum` declarations, defaults
  (`= ...`), contracts (`[valid: not_blank]`, `[valid: positive]`), inheritance,
  private dict attributes (`- _x: dict<K, V>`) and hand-written methods.
- `runtime/`: `field_error.hpp` (pure C++), `capi.hpp` + `src_capi.cpp` (the CPython C API
  backend: owned references, the object layout, Pydantic's lax reading and its ValidationError)
  and `python.hpp` (the nanobind backend of the first spike).
- `cmake/driftdomain.cmake`: `driftdomain_add_module(<target> DESIGN <dir> CONFIG <toml> SOURCES <.cpp>...)`.

Generated per domain: `model.hpp` / `model.cpp` (structs, enums, equality, validation,
declarations of the hand-written methods) and its Python face: `module.cpp` with the
backend `capi` (the default: CPython C API written out, no binding library) or
`bindings.cpp` with `nanobind`. Construction, model_validate, model_dump, model_copy,
frozen, ==, hash, repr, properties, real inheritance (isinstance works).

Object layout (capi): [PyObject_HEAD][value*][a slot per field and property][the C++ value];
a field's Python value is built on its first read and kept in its slot.

Measured on parcels (50k requirements, against Pydantic): model_validate 15.7x faster,
model_dump(json) 3.7x, check() 7x, hash 3.5x, reading fields on par; no growth over
1M create/read/copy/dump rounds.

First consumer: ~/code/parcels-cpp. Spike, 2026-10-26: local only.

## The metadomain on driftcore (DS-598)

Beside the generator, a C++ library and CLI read the metadomain's `.dd` files through driftcore and check instances
against them:

- `grammar/`: the `.dd` tree-sitter grammar, copied unchanged from the PoC (`spike/dd-poc-syntax`, `syntax/grammar`).
- `drift::dd::DdLanguage`: that grammar as a driftcore `parse::Language`.
- `drift::dd::Reader`: a domain's `.dd` files read into one dd-ir/0 document, the PoC's reader (`dd_read.py domain`) in
  C++, the same document byte for byte.
- `drift::dd::Engine`: the PoC's engine (`spike/dd-engine`) moved behind the reader: the free checks, the rules and
  the domain's checks over a dd-ir/0 instance document, the same findings byte for byte, each made by driftcore's
  catalogue of the codes the domain declares (`finding::CodeId`). A domain that prints one code with two severities
  is refused.
- `dd read FILE.dd|DIR ...`: the document on stdout.
- `dd check DOMAIN.json|FILE.dd|DIR ... INSTANCES.json`: the findings on stdout, `{"findings": [...]}`.

```bash
cmake -S . -B build && cmake --build build && (cd build && ctest)
```

driftcore comes through `cmake/fleet.cmake` at its public pin; `-DFETCHCONTENT_SOURCE_DIR_DRIFTCORE=<checkout>` builds
against a local copy.
