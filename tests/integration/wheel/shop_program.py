"""What someone who has only the shop's wheel writes (DS-1365): reads the shop's data as their own, makes each customer,
item and order, and asks what is wrong. test_domain_wheel.py runs it far from any checkout: python -I shop_program.py <data>."""
import json
import sys

import shop

KINDS = {"shop:customer": shop.Customer, "shop:item": shop.Item, "shop:order": shop.Order}


def fed(data):
    """The store with the data in it, made entity by entity; and what the module refused, by its entity."""
    store, refused = shop.Store(), {}
    for one in data:
        entity = KINDS[one["kind"]](store, one["name"])
        for name, value in one.get("attributes", {}).items():
            try:
                setattr(entity, name, value)
            except (TypeError, AttributeError) as why:
                refused[one["name"]] = f"{type(why).__name__}: {why}"
    for one in data:
        for name, targets in one.get("refs", {}).items():
            order = store.find(shop.Order, one["name"])
            for target in targets:
                if name == "placed-by":
                    order.placed_by = target
                else:
                    getattr(order, name).add(target)
    return store, refused


if __name__ == "__main__":
    with open(sys.argv[1], encoding="utf-8") as f:
        document = f.read()
    store, refused = fed(json.loads(document)["instances"])
    loaded = shop.Store()
    loaded.load(document)
    found = {name: [[f.code, f.severity, f.entity and f.entity.name, f.message] for f in s.check()] for name, s in (("made", store), ("loaded", loaded))}
    json.dump({"module": shop.__file__, "refused": refused, "found": found, "document": loaded.findings_json()}, sys.stdout)  # ASCII, so any console takes it
