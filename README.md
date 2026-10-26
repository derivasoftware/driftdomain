# driftdomain

A typed domain written in DriftSpec, generated as pure C++ with a Python face that
behaves like the Pydantic models a Python code base already uses.

- `src/driftdomain/`: the generator (`python -m driftdomain generate <design> --config driftdomain.toml --out <dir>`),
  reading the domain from `ds export`: `dataclass` and `enum` declarations, defaults
  (`= ...`), contracts (`[valid: not_blank]`, `[valid: positive]`), inheritance,
  private dict attributes (`- _x: dict<K, V>`) and hand-written methods.
- `runtime/include/driftdomain/`: `field_error.hpp` (pure C++) and `python.hpp`
  (nanobind: Pydantic's lax reading, pydantic.ValidationError, Python enums, field cache).
- `cmake/driftdomain.cmake`: `driftdomain_add_module(<target> DESIGN <dir> CONFIG <toml> SOURCES <.cpp>...)`.

Generated per domain: `model.hpp` / `model.cpp` (structs, enums, equality, validation,
declarations of the hand-written methods) and `bindings.cpp` (construction,
model_validate, model_dump, model_copy, frozen, ==, hash, repr, properties).

First consumer: ~/code/parcels-cpp. Spike, 2026-10-26: local only.
