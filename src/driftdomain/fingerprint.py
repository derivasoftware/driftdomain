"""Which domain a document or a wheel holds (DS-1379)."""
from __future__ import annotations

import hashlib
import json


class DomainFingerprint:
    """A digest of what dd read says of a domain, where it is written and how it is drawn left out: a domain's wheel
    carries the one it was generated from, and dd-live compares it with the folder's."""

    APART = ("location", "clauses", "styles", "style")

    @classmethod
    def of(cls, document: dict) -> str:
        text = json.dumps(cls.said(document), sort_keys=True, separators=(",", ":"), ensure_ascii=True)
        return hashlib.sha256(text.encode()).hexdigest()

    @classmethod
    def said(cls, value: object) -> object:
        if isinstance(value, dict):
            return {k: cls.said(v) for k, v in value.items() if k not in cls.APART}
        return [cls.said(v) for v in value] if isinstance(value, list) else value
