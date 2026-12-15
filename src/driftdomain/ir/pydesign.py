"""The design of the Python package the Python generator writes, in DriftSpec, read from the package itself (DS-1170)."""
from __future__ import annotations

import ast


class PyDesign:
    """A generated package as a DriftSpec module: each file a module of it, each enum with its members, each class with
    its bases, its fields, its class variables, its properties and its methods, as the code has them."""

    def __init__(self, files: dict[str, str], package: str, module: str, requirements: list[str], header: str):
        self.files: dict[str, str] = files
        self.package: str = package
        self.module: str = module
        self.requirements: list[str] = requirements
        self.header: str = header

    def text(self) -> str:
        """The design file: the header as a comment, the package, the generated module and a module per file."""
        tags = "".join(f"    @requirement {r}\n" for r in self.requirements)
        body = "".join(self.file(name[:-3], text) for name, text in sorted(self.files.items()) if name != "__init__.py")
        return (f"// {self.header.removeprefix('# ').rstrip()}\n\npackage {self.package} {{\n"
                f"  module {self.module} {{\n{tags}{body}  }}\n}}\n")

    def file(self, name: str, text: str) -> str:
        """A file of the package as a module of it."""
        parts = [self.cls(node) for node in ast.parse(text).body if isinstance(node, ast.ClassDef)]
        return f"    module {name} {{\n{''.join(parts)}    }}\n"

    def cls(self, node: ast.ClassDef) -> str:
        """A class: an enum with its members, or a class with its bases and members."""
        bases = [ast.unparse(b).rsplit(".", 1)[-1] for b in node.bases]
        tags = "".join(f"        @requirement {r}\n" for r in self.requirements)
        if "Enum" in bases or "_Enum" in bases:
            members = [t.id for s in node.body if isinstance(s, ast.Assign) for t in s.targets if isinstance(t, ast.Name)]
            return f"      enum {node.name} {{\n{tags}        {', '.join(members)}\n      }}\n"
        members = "".join(self.member(s) for s in node.body) + "".join(self.held(s) for s in node.body)
        extends = f" : {', '.join(bases)}" if bases else ""
        return f"      class {node.name}{extends} {{\n{tags}{members}      }}\n"

    @staticmethod
    def held(s: ast.stmt) -> str:
        """The fields __init__ gives an instance, self.<name>: <type> = ..., as fields."""
        if not (isinstance(s, ast.FunctionDef) and s.name == "__init__"):
            return ""
        out = ""
        for a in ast.walk(s):
            if isinstance(a, ast.AnnAssign) and isinstance(a.target, ast.Attribute) and ast.unparse(a.target.value) == "self":
                out += f"        {'-' if a.target.attr.startswith('_') else '+'} {a.target.attr}: {ast.unparse(a.annotation)}\n"
        return out

    def member(self, s: ast.stmt) -> str:
        """A field, a class variable, a property or a method, as DriftSpec writes it; nothing for the rest."""
        if isinstance(s, ast.AnnAssign) and isinstance(s.target, ast.Name):
            return f"        {'-' if s.target.id.startswith('_') else '+'} {s.target.id}: {ast.unparse(s.annotation)}\n"
        if isinstance(s, ast.FunctionDef) and not (s.name.startswith("__") and s.name != "__init__"):
            return self.method(s)
        return ""

    @staticmethod
    def method(s: ast.FunctionDef) -> str:
        """A method as DriftSpec writes it: static, private or a property as the code says."""
        decorators = {ast.unparse(d) for d in s.decorator_list}
        args = [a for a in s.args.posonlyargs + s.args.args if a.arg not in ("self", "cls")]
        params = ", ".join(f"{a.arg}: {ast.unparse(a.annotation)}" if a.annotation else a.arg for a in args)
        returns = f" -> {ast.unparse(s.returns)}" if s.returns else ""
        static = "static " if "staticmethod" in decorators else ""
        visibility = "-" if s.name.startswith("_") and s.name != "__init__" else "+"
        note = "   // property" if "property" in decorators else ""
        return f"        {visibility} {static}{s.name}({params}){returns}{note}\n"
