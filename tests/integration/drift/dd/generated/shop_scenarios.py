"""What a Python program does with the shop's module (DS-1364): each scenario is the shop's of shop_scenarios.c, in Python's
words. test_python_face.cpp runs them, one process each: python shop_scenarios.py <scenario> [arguments]; a claim that does
not hold ends it with its traceback."""
import copy
import ctypes
import gc
import json
import operator
import os
import pickle
import subprocess
import sys

import shop


def refused(error, work, says=""):
    try:
        work()
    except error as why:
        assert says in str(why), why
        return
    raise AssertionError(f"not refused with {error.__name__}")


def put(entity, member, value):
    return lambda: setattr(entity, member, value)


def makes_changes_and_deletes():
    s = shop.Store()
    ana = shop.Customer(s, "ana", vip=True)
    order = shop.Order(s, "first")
    bo = shop.Customer(s, "bo")
    assert type(order) is shop.Order and isinstance(ana, shop.Party) and isinstance(ana, shop.Entity)
    assert order.name == str(order) == "first" and repr(order) == "<Order first>" and ana.vip is True

    # a new entity has its defaults, and None where there is no value
    assert order.status is shop.Status.open and order.status == "open" and f"{order.status}" == "open"
    assert order.total is None
    order.total, order.status = 12, "paid"
    assert order.total == 12 and order.status is shop.Status.paid
    order.total = None
    del order.status
    assert order.total is None and order.status == "open"

    # an object is a reference: two of one entity are equal, and what one writes the other reads
    again = s.find(shop.Order, "first")
    assert again == order and again is not order and hash(again) == hash(order) and len({again, order}) == 1
    again.total = 3
    assert order.total == 3 and order != ana and order != "first"

    # found by its kind or by the one it derives from, bare or with its domain
    assert s.find(shop.Party, "bo") == bo and type(s.find(shop.Party, "bo")) is shop.Customer
    assert s.find(shop.Customer, "shop:ana") == ana and s.find(shop.Order, "ana") is None
    assert s.entities(shop.Party) == [ana, bo] and s.entities() == [ana, order, bo]

    # a deleted entity is gone for good: its name is free, its object is refused
    s.delete(ana)
    assert s.entities(shop.Party) == [bo] and repr(ana) == "<Customer, deleted>"
    refused(ReferenceError, lambda: ana.vip)
    refused(ReferenceError, put(ana, "vip", False))
    refused(ReferenceError, lambda: s.delete(ana))
    assert shop.Customer(s, "ana") != ana


def navigates_refs_both_ways():
    s = shop.Store()
    first, second = shop.Order(s, "first"), shop.Order(s, "second")
    ana = shop.Customer(s, "ana")
    one, two = shop.Item(s, "IT-1"), shop.Item(s, "IT-2")

    # targets in the order written, sources in the order made
    first.items.add(two)
    first.items.add(one)
    first.items.add(two)  # again: once
    assert first.items == [two, one] and list(first.items) == [two, one] and len(first.items) == 2
    assert first.items[0] == two and first.items[-1] == one and one in first.items and repr(first.items) == "[<Item IT-2>, <Item IT-1>]"
    refused(IndexError, lambda: first.items[2])
    second.placed_by = ana
    first.placed_by = ana
    assert ana.orders == (first, second) and first.placed_by == ana

    items = first.items  # no copy: it reads the store
    first.items = [one]
    assert items == [one] and two.ordered_in == ()
    items.remove(one)
    assert not first.items and one.ordered_in == ()
    first.items = (two, one)
    del first.items
    assert first.items == []
    first.placed_by = None
    assert first.placed_by is None and ana.orders == (second,)

    # a name written before its entity is made names it from then on, and nothing once it is deleted
    first.items.add("IT-3")
    assert first.items == []
    three = shop.Item(s, "IT-3")
    assert first.items == [three]
    s.delete(three)
    assert first.items == []
    first.items.remove("IT-3")
    shop.Item(s, "IT-3")
    assert first.items == []
    first.placed_by = "ana"
    assert first.placed_by == ana

    # a ref to any kind; one of a kind the ref does not take, which leaves what there was
    first.about.add(second)
    assert first.about == [second]
    refused(TypeError, put(first, "placed_by", one))
    assert first.placed_by == ana
    first.items = [one]
    refused(TypeError, put(first, "items", [two, ana]))
    refused(TypeError, put(first, "items", [two, "IT-1"]), "add takes a name")
    refused(TypeError, put(first, "items", "IT-1"))
    assert first.items == [one] and two.ordered_in == ()
    refused(TypeError, lambda: first.items.add(3))
    refused(AttributeError, put(ana, "orders", ()))
    refused(ValueError, lambda: first.items.add(shop.Item(shop.Store(), "IT-1")), "another store")

    # many more than the first room asked for
    many = [shop.Item(s, f"IT-{n}") for n in range(10, 20)]
    first.items = many
    assert first.items == many and all(i.ordered_in == (first,) for i in many)


def reads_and_writes_every_type():
    s = shop.Store()
    ana, item, order = shop.Customer(s, "ana"), shop.Item(s, "IT-1"), shop.Order(s, "first")
    ana.vip = True
    ana.since = "2026-12-22"
    ana.email = "ana@ávila\0"  # a field of the kind it derives from
    assert ana.vip is True and ana.since == "2026-12-22" and ana.email == "ana@ávila\0"
    item.price = 2.5
    assert item.price == 2.5
    item.price = 3
    assert item.price == 3.0 and type(item.price) is float

    # a list as written, a set and a map without order; what is read cannot be changed by mistake
    ana.aliases = ["b", "a"]
    item.tags = {"sale", "new"}
    item.stock = {"madrid": 3, "avila": 1}
    order.lines = [{"item": "IT-1"}]
    assert ana.aliases == ("b", "a") and item.tags == frozenset({"new", "sale"}) and item.stock == {"avila": 1, "madrid": 3}
    assert order.lines == ({"item": "IT-1"},) and order.lines[0]["item"] == "IT-1"
    refused(AttributeError, lambda: ana.aliases.append("c"))
    refused(TypeError, lambda: operator.setitem(item.stock, "x", 1))
    order.lines = order.lines + ({"item": "IT-2"},)  # what was read is written back
    item.stock, item.tags = item.stock, item.tags | {"old"}
    assert len(order.lines) == 2 and item.stock["madrid"] == 3 and item.tags == {"new", "sale", "old"}

    # a value of another type is refused, and what was there stays
    refused(TypeError, put(ana, "since", "yesterday"), "is not a date")
    refused(TypeError, put(order, "status", "lost"))
    refused(TypeError, put(order, "status", None))  # it always has one: del gives it its default
    refused(TypeError, put(ana, "vip", 1))
    refused(TypeError, put(order, "total", True))
    refused(OverflowError, put(order, "total", 1 << 70))
    refused(TypeError, put(item, "price", float("nan")))
    refused(TypeError, put(item, "stock", {"madrid": "three"}))
    refused(TypeError, put(item, "stock", {3: 3}))
    refused(TypeError, put(ana, "aliases", {"a", "b"}))  # a set has no order to keep
    refused(TypeError, put(ana, "aliases", "ab"))
    refused(TypeError, put(ana, "email", object()))
    knot = []
    knot.append(knot)
    refused(RecursionError, put(order, "lines", knot))
    assert ana.since == "2026-12-22" and item.stock["madrid"] == 3 and ana.aliases == ("b", "a")


def holds_an_enums_values_in_a_set():
    s = shop.Store()
    item = shop.Item(s, "IT-1", marks=["urgent", shop.Mark.cold])  # a value, or its text
    assert item.marks == {shop.Mark.urgent, shop.Mark.cold} == {"urgent", "cold"} and all(type(m) is shop.Mark for m in item.marks)
    assert type(item.marks) is frozenset and "cold" in item.marks
    item.marks |= {shop.Mark.hand_made}
    assert sorted(item.marks) == ["cold", "hand-made", "urgent"]  # a set has no order in Python: sorted gives the store's
    said = "IT-1.marks is not a set<mark>: \"lost\" is none of urgent, hand-made, cold"
    refused(TypeError, put(item, "marks", ["cold", "lost"]), said)
    refused(TypeError, lambda: shop.Item(s, "IT-2", marks={"lost"}), "\"lost\" is none of")
    assert len(item.marks) == 3 and s.find(shop.Item, "IT-2") is None
    del item.marks
    assert item.marks == frozenset()

    # a document's is a finding, as an enum's own value is, and the rest is loaded
    s.load({"ir": "dd-ir/0", "instances": [{"kind": "shop:item", "name": "IT-3", "attributes": {"marks": ["lost"], "tags": ["new"]}}]})
    three = s.find(shop.Item, "IT-3")
    assert three.tags == {"new"} and three.marks is None  # refused, as any value outside its type is, it reads as absent
    assert "IT-3.marks is not a set<mark>" in [f.message for f in s.check()]


def writes_the_same_in_every_process():
    """What the face writes, its pickle and its findings, under strings that hash otherwise in each process (DS-1282)."""
    wrote = set()
    for seed in ("1", "2", "3", "4"):
        ran = subprocess.run([sys.executable, __file__, "writes_its_sets"], env={**os.environ, "PYTHONHASHSEED": seed}, capture_output=True, text=True, encoding="utf-8")
        assert ran.returncode == 0, ran.stderr
        wrote.add(ran.stdout)
    assert len(wrote) == 1 and '"cold", "hand-made", "urgent"' in wrote.pop(), wrote


def writes_its_sets():
    s = shop.Store()
    item = shop.Item(s, "IT-1", marks=set(shop.Mark), tags={"new", "sale", "old"})
    print(pickle.dumps(s).hex(), s.findings_json(), json.dumps(sorted(item.marks)))


def refuses_and_says_why():
    s = shop.Store()
    ana = shop.Customer(s, "ana")
    refused(ValueError, lambda: shop.Customer(s, "ana"), "shop:customer ana is in the store")
    refused(TypeError, lambda: shop.Party(s, "p"), "abstract")
    refused(TypeError, lambda: shop.Entity(s, "p"))
    refused(ValueError, lambda: shop.Customer(s, ""))
    refused(UnicodeEncodeError, lambda: shop.Customer(s, "\udc80"))
    refused(TypeError, lambda: shop.Customer("s", "bo"))
    refused(TypeError, lambda: shop.Customer(s))
    refused(TypeError, lambda: shop.Customer(s, "bo", vpi=True), "vpi")
    refused(TypeError, lambda: shop.Customer(s, "bo", vip=True, since="yesterday"))
    assert s.entities() == [ana]  # none of them made anything
    refused(AttributeError, put(ana, "vpi", True))
    refused(AttributeError, lambda: ana.total)
    refused(TypeError, lambda: s.find(str, "ana"))
    refused(TypeError, lambda: s.find(shop.Entity, "ana"))
    refused(TypeError, lambda: s.delete("ana"))
    refused(ValueError, lambda: shop.Store().delete(ana), "another store")
    refused(TypeError, lambda: shop.Store(1))
    refused(TypeError, lambda: shop.Refs())
    refused(TypeError, lambda: copy.copy(shop.Order(shop.Store(), "o").items))

    class Known(shop.Customer):  # a program's own class over a kind's
        def greets(self):
            return f"hello {self.name}"

    bo = Known(s, "bo", vip=True)
    bo.seen = 1
    assert bo.greets() == "hello bo" and bo.vip and type(s.find(shop.Customer, "bo")) is shop.Customer and s.find(Known, "bo") == bo


def loads_a_document_whole_or_not_at_all():
    s = shop.Store()
    ana = shop.Customer(s, "ana")
    head = '{"ir": "dd-ir/0", "instances": ['
    for document in ("{", '{"instances": []}', '{"ir": "dd-ir/0"}', head + '{"name": "x"}]}', b"\xff",
                     head + '{"kind": "shop:item", "name": "IT-7"}, {"kind": "shop:item", "name": "IT-8", "refs": []}]}',
                     head + '{"kind": "shop:item", "name": "IT-7"}, {"kind": "shop:customer", "name": "ana"}]}'):
        refused(ValueError, lambda: s.load(document))
    refused(TypeError, lambda: s.load(head + '{"kind": "shop:item", "name": "IT-7"}, {"kind": "shop:party", "name": "p"}]}'))
    refused(TypeError, lambda: s.load(["dd-ir/0"]))
    assert s.entities() == [ana]
    s.load((head + '{"kind": "shop:order", "name": "first", "refs": {"placed-by": ["ana"]}}, {"kind": "other:thing", "name": "t"}]}').encode())
    assert s.find(shop.Order, "first").placed_by == ana
    assert type(s.entities()[-1]) is shop.Entity and s.entities()[-1].name == "t"  # of a kind the domain does not declare


def gives_a_value_again_until_a_write():
    s = shop.Store()
    ana = shop.Customer(s, "ana", email="ana@ávila", aliases=["a"])
    item, order = shop.Item(s, "IT-1", stock={"madrid": 3}, tags={"new"}), shop.Order(s, "first", lines=[{"n": "1"}])
    held = [(ana, "name"), (ana, "email"), (ana, "aliases"), (item, "stock"), (item, "tags"), (order, "lines"), (order, "status")]
    read = [getattr(e, m) for e, m in held]
    assert all(getattr(e, m) is was for (e, m), was in zip(held, read))
    assert ana.since is None and ana.since is None  # no value is kept too

    # whoever writes, each object reads what there is now; what was read before stays as it was
    other = s.find(shop.Customer, "ana")
    assert other is not ana and other.aliases == ("a",)
    ana.aliases = ["b"]
    assert other.aliases == ana.aliases == ("b",) and read[2] == ("a",)
    other.since = "2026-12-22"
    assert ana.since == "2026-12-22"
    del other.since
    assert ana.since is None
    s.load({"ir": "dd-ir/0", "instances": [{"kind": "shop:item", "name": "IT-2"}]})
    assert [getattr(e, m) for e, m in held] == read[:2] + [("b",)] + read[3:]
    s.delete(other)
    refused(ReferenceError, lambda: ana.email)
    refused(ReferenceError, lambda: ana.name)

    # an entity is never kept: a store goes with its last object, though its entities name each other
    s = shop.Store()
    second = shop.Order(s, "second", about=[])
    second.about = [second]
    assert second.about[0] == second and second.about[0] is not second


def loads_a_document_from_dicts():
    document = {"ir": "dd-ir/0", "instances": [
        {"kind": "shop:customer", "name": "ana", "attributes": {"vip": True, "aliases": ("a", "b")}},
        {"kind": "shop:item", "name": "IT-1", "attributes": {"price": 3, "stock": {"madrid": 3}}},
        {"kind": "shop:order", "name": "first", "attributes": {"lines": [{"item": "IT-1"}]}, "refs": {"placed-by": ["ana"], "items": ["IT-1"]}}]}
    s, read = shop.Store(), shop.Store()
    s.load(document)
    read.load(json.dumps(document))
    ana, item, order = s.entities()
    assert order.placed_by == ana and order.items == [item] and item.price == 3.0 and item.stock == {"madrid": 3} and ana.aliases == ("a", "b")
    assert s.check() == read.check() == [] and [e.name for e in read.entities()] == ["ana", "IT-1", "first"]

    # refused as its JSON is, and nothing of it is there
    good = {"kind": "shop:item", "name": "IT-7"}
    for error, bad in ((ValueError, {}), (ValueError, {"ir": "dd-ir/0"}), (ValueError, {"ir": "dd-ir/0", "instances": [good, {"name": "x"}]}),
                       (ValueError, {"ir": "dd-ir/0", "instances": [good, {"kind": "shop:customer", "name": "ana"}]}),
                       (TypeError, {"ir": "dd-ir/0", "instances": [good, {"kind": "shop:item", "name": object()}]}),
                       (TypeError, {"ir": "dd-ir/0", "instances": [good], 3: 3}),
                       (UnicodeEncodeError, {"ir": "dd-ir/0", "instances": [good, {"kind": "shop:item", "name": "\udc80"}]})):
        refused(error, lambda: s.load(bad))
        assert len(s.entities()) == 3
    knot = {}
    knot["knot"] = knot
    refused(RecursionError, lambda: s.load(knot))


class Regular(shop.Customer):
    """A program's own class, whose objects keep something of their own."""


def copies_and_pickles():
    s = shop.Store()
    ana, gone = Regular(s, "ana", vip=True, email="ana@ávila"), shop.Item(s, "IT-0")
    ana.visits = 3
    order = shop.Order(s, "first", placed_by=ana, items=[shop.Item(s, "IT-1", stock={"madrid": 3})])
    order.items.add("IT-9")  # names nothing yet
    s.delete(gone)

    # one entity copied alone is one more reference; a store copied is another, and so it is with what is deep-copied
    assert copy.copy(ana) == ana and copy.copy(ana).visits == 3
    twice = copy.deepcopy({"one": ana, "two": [ana, order]})
    assert twice["one"] is twice["two"][0] and type(twice["one"]) is Regular and twice["one"].visits == 3
    assert twice["two"][1].placed_by == twice["one"] != ana
    for other in (copy.copy(s), copy.deepcopy(s), pickle.loads(pickle.dumps(s))):
        assert [repr(e) for e in other.entities()] == [repr(e) for e in s.entities()]
        s.check(), other.check()
        assert other.findings_json() == s.findings_json() != ""
        other.find(shop.Customer, "ana").email = "other"
        nine = shop.Item(other, "IT-9")
        assert nine in other.find(shop.Order, "first").items and len(order.items) == 1 and ana.email == "ana@ávila"

    for protocol in range(2, pickle.HIGHEST_PROTOCOL + 1):
        a, o = pickle.loads(pickle.dumps((ana, order), protocol))
        assert o.placed_by == a != ana and a.visits == 3 and a.email == "ana@ávila" and o.items[0].stock == {"madrid": 3}
    refused(TypeError, lambda: pickle.dumps(order.items))
    refused(ReferenceError, lambda: pickle.dumps(gone))
    refused(ValueError, lambda: shop.Store().__setstate__(b"{}"))
    refused(ValueError, lambda: s.__setstate__(s.__reduce__()[2]))
    refused(TypeError, lambda: shop.Store().__setstate__("{}"))


def findings_of_a_pickle():
    """What a process that reads a pickled store on stdin finds, on stdout."""
    s, first = pickle.load(sys.stdin.buffer)
    assert first == s.entities()[0]
    s.check()
    sys.stdout.buffer.write(s.findings_json().encode())


def crosses_processes(document):
    """The shop's instances pickled here and checked by another process find what they find here."""
    s = shop.Store()
    with open(document, "rb") as f:
        s.load(f.read())
    there = subprocess.run([sys.executable, __file__, "findings_of_a_pickle"], input=pickle.dumps((s, s.entities()[0])), stdout=subprocess.PIPE, check=True)
    s.check()
    assert there.stdout == s.findings_json().encode() and b"E-ORDER-NO-CUSTOMER" in there.stdout


def checks_when_asked():
    s = shop.Store()
    assert s.check() == []
    order, item = shop.Order(s, "first"), shop.Item(s, "IT-1", price=1)
    found = s.check()  # an order may lack its customer until a check is asked for
    assert [f.code for f in found] == ["E-MULTIPLICITY", "E-ORDER-NO-CUSTOMER", "H-ITEM-UNSOLD"]
    lone = found[1]
    assert lone.severity == "error" and lone.message == "first is placed by no customer" and lone.subject == "shop:first"
    assert lone.entity == order and type(lone.entity) is shop.Order and lone.fails is True and lone.apart is False
    assert lone.file is None and lone.line is None
    assert found[2].entity == item and found[2].fails is False and found[2].apart is True

    # the entity of a finding is the live one: mended through it, the next check finds nothing
    ana = shop.Customer(s, "ana")
    lone.entity.placed_by = ana
    order.items.add(item)
    assert s.check() == [] and s.findings_json() == '{\n  "findings": []\n}\n' and len(found) == 3
    s.delete(ana)  # and what a deletion breaks is found
    assert [f.code for f in s.check()] == ["E-ORDER-NO-CUSTOMER", "N-REF-OPEN"]

    # the document is of what the store holds now, whoever checked and when
    shop.Customer(s, "ana")
    assert s.findings_json() == '{\n  "findings": []\n}\n'
    unchecked = shop.Store()
    shop.Order(unchecked, "first")
    assert "E-ORDER-NO-CUSTOMER" in unchecked.findings_json() == unchecked.findings_json()


def an_entity_keeps_its_store():
    ana = shop.Customer(shop.Store(), "ana", vip=True)
    assert ana.vip and ana.name == "ana"
    items = shop.Order(shop.Store(), "first").items
    assert len(items) == 0


def findings_of(document):
    """The findings document of an instance document, on stdout."""
    s = shop.Store()
    with open(document, "rb") as f:
        s.load(f.read())
    s.check()
    sys.stdout.buffer.write(s.findings_json().encode())  # its bytes: Windows writes a text's lines its own way


class HeapEntry(ctypes.Structure):
    """Windows' PROCESS_HEAP_ENTRY: a block of a heap, and what HeapWalk goes on from."""
    _fields_ = [("data", ctypes.c_void_p), ("size", ctypes.c_uint32), ("overhead", ctypes.c_uint8), ("region", ctypes.c_uint8),
                ("flags", ctypes.c_uint16), ("rest", ctypes.c_void_p * 3)]
    BUSY = 4


def held_on_windows():
    """The bytes of the process's heap in use: Python's C library and the module's own both allocate there."""
    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel.GetProcessHeap.restype = ctypes.c_void_p
    kernel.HeapWalk.argtypes = [ctypes.c_void_p, ctypes.POINTER(HeapEntry)]
    kernel.HeapLock.argtypes = kernel.HeapUnlock.argtypes = [ctypes.c_void_p]
    heap, entry, held = kernel.GetProcessHeap(), HeapEntry(), 0
    at = ctypes.pointer(entry)
    assert kernel.HeapLock(heap)
    try:
        while kernel.HeapWalk(heap, at):
            if entry.flags & HeapEntry.BUSY:
                held += entry.size
        ended = ctypes.get_last_error()
    finally:
        kernel.HeapUnlock(heap)
    assert ended == 259, f"HeapWalk stopped before the heap's end: error {ended}"  # ERROR_NO_MORE_ITEMS
    return held


def held_bytes():
    """The bytes the process holds: every allocation's under ASan, else the C library's."""
    if sys.platform == "win32":
        return held_on_windows()
    process = ctypes.CDLL(None)
    try:
        count = process.__sanitizer_get_current_allocated_bytes
    except AttributeError:
        class Info(ctypes.Structure):
            _fields_ = [(name, ctypes.c_size_t) for name in "arena ordblks smblks hblks hblkhd usmblks fsmblks uordblks fordblks keepcost".split()]
        process.mallinfo2.restype = Info
        info = process.mallinfo2()
        return info.uordblks + info.hblkhd
    count.restype = ctypes.c_size_t
    return count()


def a_round():
    """Everything the face does, its refusals too."""
    makes_changes_and_deletes()
    navigates_refs_both_ways()
    reads_and_writes_every_type()
    holds_an_enums_values_in_a_set()
    refuses_and_says_why()
    loads_a_document_whole_or_not_at_all()
    gives_a_value_again_until_a_write()
    loads_a_document_from_dicts()
    copies_and_pickles()
    checks_when_asked()
    an_entity_keeps_its_store()


def leaks_nothing(rounds):
    """Round after round, the process holds what it held: neither Python's blocks nor the C library's bytes keep growing.
    What a round leaves behind is there after each one, so every stretch of rounds grows by it: by a block a round at
    least, or 16 bytes, malloc's least. Python's own caches fill for some hundreds of rounds, then come and go: a stretch
    that does not grow comes soon, and with a leak never."""
    rounds = int(rounds)
    empty = held_bytes()
    block = ctypes.create_string_buffer(100_000)
    assert held_bytes() - empty >= len(block), "a block held is not seen, and a leak would not be"
    del block
    grown, before = [], None
    for _ in range(20):
        for _ in range(rounds):
            a_round()
        gc.collect()
        now = held_bytes(), sys.getallocatedblocks()
        if before:
            grown.append((now[0] - before[0], now[1] - before[1]))
            if grown[-1][0] < 16 * rounds and grown[-1][1] < rounds:
                return
        before = now
    raise AssertionError(f"every stretch of {rounds} rounds grows, by (bytes, blocks): {grown}")


if __name__ == "__main__":
    globals()[sys.argv[1]](*sys.argv[2:])
