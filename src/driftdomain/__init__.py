"""driftdomain: a typed domain written in DriftSpec, generated as C++ with its Python face.

The domain is a set of `dataclass` and `enum` declarations in .ds files; `ds export`
gives their model; driftdomain writes the C++ structs (pure C++, no Python), their
validation, and a nanobind binding that behaves like the Pydantic models a Python
code base already uses.
"""
__version__ = "0.0.1"
