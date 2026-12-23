"""A domain's wheel (DS-1365): its compiled Python module and the module's types, as one file pip installs. The standard
library only: driftdomain_wheel (cmake/driftdomain_wheel.cmake) runs it once the module is linked."""
from __future__ import annotations

import argparse
import base64
import hashlib
import re
import sysconfig
import zipfile
from pathlib import Path

from driftdomain.streams import Streams


class DomainWheel:
    """<name>-<version>-cp310-abi3-<platform>.whl. The module is a package of its own, which is what lets it carry its
    types (PEP 561): <module>/__init__.abi3.so (__init__.pyd on Windows), <module>/__init__.pyi and py.typed. The same files give the same bytes."""

    TAG = "cp310-abi3"  # CPython's stable API as of 3.10, which driftdomain_generate compiles the module on
    NAME = re.compile(r"[A-Za-z0-9]([A-Za-z0-9._-]*[A-Za-z0-9])?")
    VERSION = re.compile(r"\d+(\.\d+)*((a|b|rc)\d+)?(\.post\d+)?(\.dev\d+)?(\+[a-z0-9]+(\.[a-z0-9]+)*)?")

    def __init__(self, name: str, version: str, module: str, summary: str = "", platform: str = ""):
        if not self.NAME.fullmatch(name):
            raise ValueError(f"{name!r} is no name a wheel can have")
        if not self.VERSION.fullmatch(version):
            raise ValueError(f"{version!r} is no version a wheel can have, as 1.2.3")
        if "\n" in summary:
            raise ValueError("a wheel's summary is one line")
        self.name: str = name
        self.version: str = version
        self.module: str = module
        self.summary: str = summary or f"The domain {module}, held and checked in C++."
        self.platform: str = re.sub(r"[-.]", "_", platform or sysconfig.get_platform())

    def stem(self) -> str:
        """The name and version as a wheel's file and its .dist-info are called."""
        return f"{re.sub(r'[-_.]+', '_', self.name).lower()}-{self.version}"

    def file_name(self) -> str:
        return f"{self.stem()}-{self.TAG}-{self.platform}.whl"

    def files(self, library: Path, types: Path, notices: list[Path]) -> dict[str, bytes]:
        """What the wheel holds, by its path, but for the list of it."""
        info = f"{self.stem()}.dist-info"
        metadata = [f"Metadata-Version: 2.1\nName: {self.name}\nVersion: {self.version}\nSummary: {self.summary}\nRequires-Python: >=3.10\n"]
        metadata += [f"License-File: {n.name}\n" for n in notices]
        library_name = "__init__.pyd" if library.suffix == ".pyd" else "__init__.abi3.so"
        out = {f"{self.module}/{library_name}": library.read_bytes(), f"{self.module}/__init__.pyi": types.read_bytes(),
               f"{self.module}/py.typed": b"", f"{info}/METADATA": "".join(metadata).encode(),
               f"{info}/WHEEL": f"Wheel-Version: 1.0\nGenerator: driftdomain\nRoot-Is-Purelib: false\nTag: {self.TAG}-{self.platform}\n".encode()}
        for n in notices:
            if f"{info}/licenses/{n.name}" in out:
                raise ValueError(f"two notices are called {n.name}")
            out[f"{info}/licenses/{n.name}"] = n.read_bytes()
        return out

    @staticmethod
    def record(files: dict[str, bytes], itself: str) -> bytes:
        """The list of what is installed: each file with its digest and its size, and the list itself with neither."""
        def digest(data: bytes) -> str:
            return base64.urlsafe_b64encode(hashlib.sha256(data).digest()).rstrip(b"=").decode()
        return "".join([*(f"{path},sha256={digest(data)},{len(data)}\n" for path, data in files.items()), f"{itself},,\n"]).encode()

    def write(self, library: Path, types: Path, out: Path, notices: list[Path] | None = None) -> Path:
        """The wheel, in the folder; one of that name is replaced whole."""
        files = self.files(library, types, notices or [])
        listed = f"{self.stem()}.dist-info/RECORD"
        files[listed] = self.record(files, listed)
        out.mkdir(parents=True, exist_ok=True)
        path, part = out / self.file_name(), out / (self.file_name() + ".part")
        with zipfile.ZipFile(part, "w", zipfile.ZIP_DEFLATED) as wheel:
            for name, data in files.items():
                entry = zipfile.ZipInfo(name)  # dated 1980 whenever it is made
                entry.compress_type = zipfile.ZIP_DEFLATED
                entry.external_attr = (0o100755 if name.endswith((".so", ".pyd")) else 0o100644) << 16
                wheel.writestr(entry, data)
        return part.replace(path)

    @classmethod
    def main(cls, argv: list[str] | None = None) -> int:
        Streams.utf8()
        ap = argparse.ArgumentParser(prog="python -m driftdomain.wheel", description=cls.__doc__)
        ap.add_argument("library", type=Path, help="the module, compiled on the stable API")
        ap.add_argument("types", type=Path, help="its .pyi")
        ap.add_argument("--module", required=True)
        ap.add_argument("--version", required=True)
        ap.add_argument("--name", help="the distribution's, the module's when not given")
        ap.add_argument("--summary", default="")
        ap.add_argument("--notice", type=Path, action="append", default=[], help="a licence or notice the wheel carries")
        ap.add_argument("--out", type=Path, required=True)
        args = ap.parse_args(argv)
        try:
            print(cls(args.name or args.module, args.version, args.module, args.summary).write(args.library, args.types, args.out, args.notice))
        except ValueError as why:
            ap.error(str(why))
        return 0


if __name__ == "__main__":
    raise SystemExit(DomainWheel.main())
