"""What a diagnostic says in other words than a check, in the words ds's checks are written from (DS-1379)."""
from __future__ import annotations


class DsForms:
    """An equality in the form ds's expressions have: `x is flag` compares the flag with true, and is the flag; that none
    of what a ref reaches passes is a count equal to 0, and is not any of it. A count of parameters stays a number."""

    @staticmethod
    def plain(e: dict, op: str) -> dict:
        """The same condition, said so; e itself when it has no other form."""
        if op == "==" and e["r"].get("lit") is True:
            return e["l"]
        count, zero = (e["l"], e["r"]) if "quant" in e["l"] else (e["r"], e["l"])
        if count.get("quant") != "count" or zero != {"lit": 0} or count["in"].get("path", [])[1:] == ["params"]:
            return e
        some = {**count, "quant": "any"}
        return {"op": "not", "e": some} if op == "==" else some
