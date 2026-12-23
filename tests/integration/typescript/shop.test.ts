// The shop domain (tests/fixtures/capi/shop) used from TypeScript (DS-1367): what shop_scenarios.c does from C, over the
// face CMakeLists.txt beside this generates and builds, and the findings of dd's engine over the same instances,
// kept beside them.
import { readFileSync } from "node:fs";
import { fileURLToPath } from "node:url";
import ts from "typescript";
import { beforeAll, describe, expect, test } from "vitest";

import { Entity, Refusal, type Status as RefusalStatus } from "../../../build/typescript/shop_generated/typescript/dd_face.js";
import { Customer, Item, type Mark, Order, Party, ShopStore, Status } from "../../../build/typescript/shop_generated/typescript/shop.js";

const face = new URL("../../../build/typescript/shop_generated/typescript/", import.meta.url);
const bytes = readFileSync(new URL("shop.wasm", face));
const fixture = (name: string): string => new URL(`../../fixtures/capi/shop/${name}`, import.meta.url).pathname;
let shop: WebAssembly.Module;
beforeAll(async () => {
  shop = await WebAssembly.compile(bytes);
});

/** The refusal of what is done, by its status and its message. */
const refused = (status: RefusalStatus, work: () => unknown, message: string | RegExp = /./): void => {
  let said: unknown;
  try {
    work();
  } catch (error) {
    said = error;
  }
  expect(said).toBeInstanceOf(Refusal);
  expect((said as Refusal).status).toBe(status);
  expect((said as Refusal).message).toMatch(message);
};

describe("the shop from TypeScript", () => {
  test("makes, changes and deletes entities", async () => {
    const store = await ShopStore.open(shop);
    const ana = new Customer(store, "ana", { vip: true, aliases: new Set(["a", "an"]) });
    const order = new Order(store, "first");
    const bo = new Customer(store, "bo");
    expect([order.name, order.kind, order.store, `${order}`]).toEqual(["first", "shop:order", store, "shop:order first"]);
    expect([ana.vip, ana.aliases]).toEqual([true, ["a", "an"]]);

    // a new entity has its defaults, and undefined where there is no value
    expect([order.status, order.total, Status]).toEqual(["open", undefined, ["open", "paid"]]);
    order.total = 12;
    order.status = "paid";
    expect([order.status, order.total]).toEqual(["paid", 12]);
    order.total = undefined;
    order.status = undefined;
    expect([order.status, order.total]).toEqual(["open", undefined]);

    // found by its kind or by the one it derives from, bare or with its domain, and always the same object
    expect(store.find(Party, "bo")).toBe(bo);
    expect(store.find(Customer, "shop:ana")).toBe(ana);
    expect(store.find(Order, "ana")).toBeUndefined();
    expect(bo).toBeInstanceOf(Party);

    // walked in the order made, also past one deleted on the way
    expect([...store.all()]).toEqual([ana, order, bo]);
    const parties = store.all(Party);
    expect(parties.next().value).toBe(ana);
    store.delete(ana);
    expect([...parties]).toEqual([bo]);

    // a deleted entity is gone for good, whoever has its name now
    refused("gone", () => ana.name);
    refused("gone", () => store.delete(ana));
    const again = new Customer(store, "ana");
    expect([store.has(ana), store.has(again), again === ana, `${ana}`]).toEqual([false, true, false, "shop:customer (deleted)"]);
  });

  test("navigates refs both ways", async () => {
    const store = await ShopStore.open(shop);
    const first = new Order(store, "first"), second = new Order(store, "second");
    const ana = new Customer(store, "ana"), bo = new Customer(store, "bo");
    const one = new Item(store, "IT-1"), two = new Item(store, "IT-2");

    // targets in the order written, each once; sources in the order made
    first.items.add(two).add(one).add(two);
    expect([...first.items]).toEqual([two, one]);
    expect([first.items.size, first.items.has(one), second.items.has(one)]).toEqual([2, true, false]);
    second.placedBy = ana;
    first.placedBy = ana;
    expect(first.placedBy).toBe(ana);
    expect(ana.orders).toEqual([first, second]);
    first.placedBy = bo;  // the one it named goes
    expect([first.placedBy, ana.orders, bo.orders]).toEqual([bo, [second], [first]]);
    first.placedBy = undefined;
    expect([first.placedBy, bo.orders]).toEqual([undefined, []]);

    first.items.delete(two);
    expect(two.orderedIn).toEqual([]);
    first.items = [one, two];
    expect([...first.items]).toEqual([one, two]);
    first.items = first.items;
    expect([...first.items]).toEqual([one, two]);
    first.items.clear();
    expect(one.orderedIn).toEqual([]);

    // more than the first call has room for
    const many = Array.from({ length: 300 }, (_, i) => new Item(store, `IT-1${i}`));
    second.items = many;
    expect([...second.items]).toEqual(many);

    // a name written before its entity is made names it from then on, and nothing once it is deleted
    first.items.add("IT-3");
    first.placedBy = "eve";
    expect([first.items.size, first.placedBy]).toEqual([0, undefined]);
    const three = new Item(store, "IT-3"), eve = new Customer(store, "eve");
    expect([[...first.items], first.placedBy]).toEqual([[three], eve]);
    store.delete(three);
    expect(first.items.size).toBe(0);
    first.items.delete("IT-3");
    new Item(store, "IT-3");
    expect(first.items.size).toBe(0);

    // a ref to any kind
    first.about.add(second).add(ana);
    expect([...first.about]).toEqual([second, ana]);
  });

  test("reads and writes every type", async () => {
    const store = await ShopStore.open(shop);
    const ana = new Customer(store, "ana"), item = new Item(store, "IT-1"), order = new Order(store, "first");
    ana.since = "2026-12-22";
    expect(ana.since).toBe("2026-12-22");
    for (const email of ["ana@ávila", "a\0b", "", "é", "x".repeat(24), "x".repeat(25), "😀".repeat(5000), "\ufeffa"]) {
      ana.email = email;
      expect(ana.email).toBe(email);
    }
    item.price = 2.5;
    expect(item.price).toBe(2.5);
    item.price = 3;
    expect(item.price).toBe(3);
    item.price = 1e300;
    expect(item.price).toBe(1e300);
    order.total = Number.MIN_SAFE_INTEGER;
    expect(order.total).toBe(Number.MIN_SAFE_INTEGER);

    // half a character is refused, not written as another
    expect(() => (ana.email = "a\ud800")).toThrow(Refusal);
    expect(ana.email).toBe("\ufeffa");

    // a list as written, a set and a map sorted, each a copy
    ana.aliases = ["b", "a"];
    expect(ana.aliases).toEqual(["b", "a"]);
    expect(() => (ana.aliases as string[]).push("c")).toThrow(TypeError);
    item.tags = ["sale", "new", "sale"];
    expect([...item.tags!]).toEqual(["new", "sale"]);
    expect(item.tags).toBeInstanceOf(Set);
    item.marks = ["urgent", "cold", "hand-made"];
    expect([...item.marks!]).toEqual(["cold", "hand-made", "urgent"]);
    expect(() => (item.marks = ["lost" as Mark])).toThrow('IT-1.marks is not a set<mark>: "lost" is none of urgent, hand-made, cold');
    expect(item.marks!.has("urgent")).toBe(true);
    item.stock = { madrid: 3, avila: 1, ["__proto__"]: 2 };
    expect(Object.entries(item.stock!)).toEqual([["__proto__", 2], ["avila", 1], ["madrid", 3]]);
    (item as { stock: unknown }).stock = new Map([["toledo", 4]]);
    expect(item.stock).toEqual({ toledo: 4 });
    order.lines = [{ item: "IT-1" }, { item: "IT-2", note: "two" }];
    expect(order.lines).toEqual([{ item: "IT-1" }, { item: "IT-2", note: "two" }]);
    expect(Object.isFrozen(order.lines![0])).toBe(true);
  });

  test("a refusal says its status and why, and changes nothing", async () => {
    const store = await ShopStore.open(shop), other = await ShopStore.open(shop);
    const ana = new Customer(store, "ana", { since: "2026-12-22" }), one = new Item(store, "IT-1", { stock: { madrid: 3 } });
    const order = new Order(store, "first", { placedBy: ana, items: [one] });
    const all = [...store.all()];
    refused("exists", () => new Customer(store, "ana"), "shop:customer ana is in the store");
    refused("argument", () => new Customer(store, ""));
    refused("argument", () => new Customer(store, "\ud800"));
    refused("abstract", () => Reflect.construct(Party, [store, "p"]), /abstract/);
    refused("type", () => new Order(store, "second", { items: [one], status: "lost" as Status }), "second.status is not a status");
    expect(() => new Order(store, "second", { totl: 1 } as object)).toThrow("shop:order has no totl");
    expect([...store.all()]).toEqual(all);
    expect(one.orderedIn).toEqual([order]);

    // values of another type, whatever JavaScript would make of them
    const loose = { ana, one, order } as unknown as Record<string, Record<string, unknown>>;
    for (const [entity, field, value] of [
      ["ana", "since", "yesterday"], ["ana", "since", new Date()], ["ana", "vip", 1], ["ana", "email", 5], ["ana", "email", null],
      ["ana", "email", "\ud800"], ["ana", "aliases", "ab"], ["ana", "aliases", [1]], ["ana", "aliases", [undefined]],
      ["one", "price", NaN], ["one", "price", "2"], ["one", "stock", { madrid: "three" }], ["one", "stock", new Set(["madrid"])],
      ["one", "stock", [["madrid", 3]]], ["order", "total", 1.5], ["order", "total", 2 ** 60], ["order", "status", "lost"],
      ["order", "status", () => "paid"]] as const) {
      const was = loose[entity]![field];
      expect(() => { loose[entity]![field] = value; }, `${entity}.${field} = ${String(value)}`).toThrow(Refusal);
      expect(loose[entity]![field]).toEqual(was);
    }
    expect(() => { loose["order"]!["totl"] = 1; }).toThrow(TypeError);

    // refs: another kind, another store, one of many refused
    const two = new Item(store, "IT-2");
    refused("type", () => { loose["order"]!["placedBy"] = one; }, "first.placed-by takes no shop:item");
    refused("type", () => { order.placedBy = "IT-1"; });
    refused("type", () => { loose["order"]!["items"] = [two, ana]; });
    refused("argument", () => { loose["order"]!["items"] = [two, "IT-9"]; });
    refused("argument", () => order.items.add(new Item(other, "IT-1")), "shop:item IT-1 is of another store");
    refused("argument", () => store.delete(new Item(other, "IT-3")));
    expect([order.placedBy, [...order.items], two.orderedIn]).toEqual([ana, [one], []]);

    // an int no number holds exactly is refused, not rounded
    store.load({ ir: "dd-ir/0", instances: [{ kind: "shop:order", name: "big", attributes: { total: 0 } }] });
    store.load('{"ir": "dd-ir/0", "instances": [{"kind": "shop:order", "name": "bigger", "attributes": {"total": 9007199254740993}}]}');
    refused("type", () => store.find(Order, "bigger")!.total, /past the ints/);

    expect(() => Reflect.construct(ShopStore, [])).toThrow("ShopStore is opened with ShopStore.open");
    expect(() => store.find(Date as never, "ana")).toThrow("Date is no kind of a domain");
  });

  test("loads a document whole or not at all", async () => {
    const store = await ShopStore.open(shop);
    const ana = new Customer(store, "ana");
    const item = { kind: "shop:item", name: "IT-7" };
    for (const document of ["{", "", { instances: [] }, { ir: "dd-ir/0" }, { ir: "dd-ir/0", instances: [item, { name: "x" }] }])
      refused("document", () => store.load(document));
    refused("argument", () => store.load('{"ir": "dd-ir/0", "instances": [{"kind": "shop:item", "name": "\ud800"}]}'));
    refused("exists", () => store.load({ ir: "dd-ir/0", instances: [item, { kind: "shop:customer", name: "ana" }] }));
    refused("abstract", () => store.load({ ir: "dd-ir/0", instances: [item, { kind: "shop:party", name: "p" }] }));
    expect([...store.all()]).toEqual([ana]);

    // beside what the store holds, and naming it; an instance of a kind the domain does not declare is an Entity
    store.load({ ir: "dd-ir/0", instances: [{ kind: "shop:order", name: "first", refs: { "placed-by": ["ana"] } }, { kind: "shop:ghost", name: "g" }] });
    expect(store.find(Order, "first")!.placedBy).toBe(ana);
    const ghost = [...store.all()][2]!;
    expect([ghost.constructor, ghost.kind, ghost.name]).toEqual([Entity, undefined, "g"]);
    // many instances, past the memory the module starts with
    store.load({ ir: "dd-ir/0", instances: Array.from({ length: 30000 }, (_, i) => ({ kind: "shop:item", name: `IT-${i}`, attributes: { price: i } })) });
    expect([store.find(Item, "IT-29999")!.price, ana.name]).toEqual([29999, "ana"]);
  });

  test("checks when asked, each finding with its entity", async () => {
    const store = await ShopStore.open(shop);
    expect(store.check()).toEqual([]);
    const order = new Order(store, "first"), item = new Item(store, "IT-1", { price: 1 });

    // an order may lack its customer until a check is asked for
    const found = store.check();
    expect(found.map((f) => f.code)).toEqual(["E-MULTIPLICITY", "E-ORDER-NO-CUSTOMER", "H-ITEM-UNSOLD"]);
    expect(found[1]).toEqual({
      code: "E-ORDER-NO-CUSTOMER", severity: "error", message: "first is placed by no customer", subject: "shop:first",
      entity: order, location: undefined, fails: true, apart: false,
    });
    expect([found[1]!.entity === order, found[2]!.entity === item, found[2]!.fails, found[2]!.apart]).toEqual([true, true, false, true]);

    // mended through the finding's own entity, and broken again by a deletion
    const ana = new Customer(store, "ana"), broken = found[1]!.entity;
    if (!(broken instanceof Order)) throw new Error("the finding is about an order");
    broken.placedBy = ana;
    broken.items.add(item);
    expect(store.check()).toEqual([]);
    expect(store.report()).toBe('{\n  "findings": []\n}\n');
    store.delete(ana);
    expect(store.check().map((f) => [f.code, f.entity])).toEqual([["E-ORDER-NO-CUSTOMER", order], ["N-REF-OPEN", order]]);

    // the document is of what the store holds now, whoever checked and when
    new Customer(store, "ana");
    expect(store.report()).toBe('{\n  "findings": []\n}\n');
    const unchecked = await ShopStore.open(shop);
    new Order(unchecked, "first");
    expect(unchecked.report()).toContain("E-ORDER-NO-CUSTOMER");
  });

  test("the shop's instances find what dd check finds, byte for byte", async () => {
    const expected = readFileSync(fixture("shop.findings.json"), "utf8");  // test_python_face holds it to dd's engine
    const store = await ShopStore.open(shop);
    store.load(readFileSync(fixture("shop.instances.json"), "utf8"));
    const found = store.check();
    expect(store.report()).toBe(expected);
    const document = JSON.parse(expected) as Record<"findings" | "coverage", { code: string; message: string }[]>;
    const said = (apart: boolean) => found.filter((f) => f.apart === apart).map((f) => [f.code, f.message]);
    expect(said(false)).toEqual(document.findings.map((f) => [f.code, f.message]));
    expect(said(true)).toEqual(document.coverage.map((f) => [f.code, f.message]));
    expect(new Set(found.map((f) => f.code))).toEqual(new Set(["E-ATTR-TYPE", "E-ATTR-MISSING", "E-ATTR-UNKNOWN", "E-NAME-PATTERN", "E-MULTIPLICITY",
      "N-REF-OPEN", "E-ORDER-NO-CUSTOMER", "W-ORDER-PAID-EMPTY", "H-ITEM-UNSOLD"]));
    const bo = found.find((f) => f.code === "E-ATTR-TYPE")!;
    expect([bo.entity, bo.location]).toEqual([store.find(Customer, "bo"), { file: "shop.dd", line: 5 }]);
    (bo.entity as Customer).since = "2026-02-01";
    expect(store.check().length).toBe(found.length - 1);
  });

  test("opens from a response with nothing Node alone has", async () => {
    const store = await ShopStore.open(Promise.resolve(new Response(new Uint8Array(bytes))));
    new Item(store, "IT-1");
    expect(store.check().map((f) => f.code)).toEqual(["E-ATTR-MISSING", "H-ITEM-UNSOLD"]);
    await expect(ShopStore.open(new Response(null, { status: 404, statusText: "Not Found" }))).rejects.toThrow("the module: 404 Not Found");

    expect([...(await ShopStore.open(bytes)).all()]).toEqual([]);  // as a file read in Node gives them

    // every name the modules read that is not the language's own: each is a browser's too
    const program = ts.createProgram(["shop.js", "dd_face.js"].map((f) => fileURLToPath(new URL(f, face))), {
      allowJs: true, checkJs: true, noEmit: true, noImplicitAny: false, types: [], lib: ["lib.es2022.d.ts"], target: ts.ScriptTarget.ES2022, module: ts.ModuleKind.ES2022,
    });
    const names = ts.getPreEmitDiagnostics(program).map((d) => /^Cannot find name '(\w+)'/.exec(ts.flattenDiagnosticMessageText(d.messageText, " "))?.[1]);
    expect(new Set(names.filter((name) => name !== undefined))).toEqual(new Set(["TextEncoder", "TextDecoder", "WebAssembly", "performance"]));
  }, 60000);
});
