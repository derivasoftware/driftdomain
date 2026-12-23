"""The standard streams of driftdomain's commands and of the Python programs it runs (DS-1391)."""
import os
import sys


class Streams:
    """UTF-8 on every system. Left to it, Python's streams in a pipe are cp1252 on Windows, where a path or a message with
    a letter outside it ends the command that prints it, and one that reads it reads something else."""

    CHILD = {"PYTHONIOENCODING": "utf-8"}

    @staticmethod
    def utf8() -> None:
        """This process's, whose errors are still told as Python tells them. A stream a test put in its place is left."""
        for stream, errors in ((sys.stdin, "strict"), (sys.stdout, "strict"), (sys.stderr, "backslashreplace")):
            if hasattr(stream, "reconfigure"):
                stream.reconfigure(encoding="utf-8", errors=errors)

    @staticmethod
    def child() -> dict[str, str]:
        """The environment of a Python program whose three streams are read and written as UTF-8 here."""
        return {**os.environ, **Streams.CHILD}
