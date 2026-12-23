// The shop domain (tests/fixtures/capi/shop) used from TypeScript (DS-1367): what shop_scenarios.c does from C, over the
// face CMakeLists.txt beside this generates and builds, and the findings of dd's engine over the same instances,
// kept beside them.
import { readFileSync } from "node:fs";
import { fileURLToPath } from "node:url";
import ts from "typescript";
import { beforeAll, describe, expect, test } from "vitest";

import { Entity, Refusal, type Status as RefusalStatus } from "../../../build/typescript/shop_generated/typescript/dd_face.js";
import * as shop from "../../../build/typescript/shop_generated/typescript/shop.js";

const face = new URL("../../../build/typescript/shop_generated/typescript/", import.meta.url);
const bytes = readFileSync(new URL("shop.wasm", face));
const fixture = (name: string): string => new URL(`../../fixtures/capi/shop/${name}`, import.meta.url).pathname;
let wasm: WebAssembly.Module;
beforeAll(async () => {
  wasm = await WebAssembly.compile(bytes);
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
    const store = await shop.ShopStore.open(wasm);
    const ana = new shop.customer(store, "ana", { vip: true, aliases: new Set(["a", "an"]) });
    const order = new shop.order(store, "first");
    const bo = new shop.customer(store, "bo");
    expect([order.$name, order.$kind, order.$store, `${order}`]).toEqual(["first", "shop:order", store, "shop:order first"]);
    expect([ana.vip, ana.aliases]).toEqual([true, ["a", "an"]]);

    // a new entity has its defaults, and undefined where there is no value
    expect([order.status, order.total, shop.status]).toEqual(["open", undefined, ["open", "paid"]]);
    order.total = 12;
    order.status = "paid";
    expect([order.status, order.total]).toEqual(["paid", 12]);
    order.total = undefined;
    order.status = undefined;
    expect([order.status, order.total]).toEqual(["open", undefined]);

    // found by its kind or by the one it derives from, bare or with its domain, and always the same object
    expect(store.find(shop.party, "bo")).toBe(bo);
    expect(store.find(shop.customer, "shop:ana")).toBe(ana);
    expect(store.find(shop.order, "ana")).toBeUndefined();
    expect(bo).toBeInstanceOf(shop.party);

    // walked in the order made, also past one deleted on the way
    expect([...store.all()]).toEqual([ana, order, bo]);
    const parties = store.all(shop.party);
    expect(parties.next().value).toBe(ana);
    store.delete(ana);
    expect([...parties]).toEqual([bo]);

    // a deleted entity is gone for good, whoever has its name now
    refused("gone", () => ana.$name);
    refused("gone", () => store.delete(ana));
    const again = new shop.customer(store, "ana");
    expect([store.has(ana), store.has(again), again === ana, `${ana}`]).toEqual([false, true, false, "shop:customer (deleted)"]);
  });

  test("navigates refs both ways", async () => {
    const store = await shop.ShopStore.open(wasm);
    const first = new shop.order(store, "first"), second = new shop.order(store, "second");
    const ana = new shop.customer(store, "ana"), bo = new shop.customer(store, "bo");
    const one = new shop.item(store, "IT-1"), two = new shop.item(store, "IT-2");

    // targets in the order written, each once; sources in the order made
    first.items.add(two).add(one).add(two);
    expect([...first.items]).toEqual([two, one]);
    expect([first.items.size, first.items.has(one), second.items.has(one)]).toEqual([2, true, false]);
    second.placed_by = ana;
    first.placed_by = ana;
    expect(first.placed_by).toBe(ana);
    expect(ana.orders).toEqual([first, second]);
    first.placed_by = bo;  // the one it named goes
    expect([first.placed_by, ana.orders, bo.orders]).toEqual([bo, [second], [first]]);
    first.placed_by = undefined;
    expect([first.placed_by, bo.orders]).toEqual([undefined, []]);

    first.items.delete(two);
    expect(two.ordered_in).toEqual([]);
    first.items = [one, two];
    expect([...first.items]).toEqual([one, two]);
    first.items = first.items;
    expect([...first.items]).toEqual([one, two]);
    first.items.clear();
    expect(one.ordered_in).toEqual([]);

    // more than the first call has room for
    const many = Array.from({ length: 300 }, (_, i) => new shop.item(store, `IT-1${i}`));
    second.items = many;
    expect([...second.items]).toEqual(many);

    // a name written before its entity is made names it from then on, and nothing once it is deleted
    first.items.add("IT-3");
    first.placed_by = "eve";
    expect([first.items.size, first.placed_by]).toEqual([0, undefined]);
    const three = new shop.item(store, "IT-3"), eve = new shop.customer(store, "eve");
    expect([[...first.items], first.placed_by]).toEqual([[three], eve]);
    store.delete(three);
    expect(first.items.size).toBe(0);
    first.items.delete("IT-3");
    new shop.item(store, "IT-3");
    expect(first.items.size).toBe(0);

    // a ref to any kind
    first.about.add(second).add(ana);
    expect([...first.about]).toEqual([second, ana]);
  });

  test("reads and writes every type", async () => {
    const store = await shop.ShopStore.open(wasm);
    const ana = new shop.customer(store, "ana"), item = new shop.item(store, "IT-1"), order = new shop.order(store, "first");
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
    expect(() => (item.marks = ["lost" as shop.mark])).toThrow('IT-1.marks is not a set<mark>: "lost" is none of urgent, hand-made, cold');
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
    const store = await shop.ShopStore.open(wasm), other = await shop.ShopStore.open(wasm);
    const ana = new shop.customer(store, "ana", { since: "2026-12-22" }), one = new shop.item(store, "IT-1", { stock: { madrid: 3 } });
    const order = new shop.order(store, "first", { placed_by: ana, items: [one] });
    const all = [...store.all()];
    refused("exists", () => new shop.customer(store, "ana"), "shop:customer ana is in the store");
    refused("argument", () => new shop.customer(store, ""));
    refused("argument", () => new shop.customer(store, "\ud800"));
    refused("abstract", () => Reflect.construct(shop.party, [store, "p"]), /abstract/);
    refused("type", () => new shop.order(store, "second", { items: [one], status: "lost" as shop.status }), "second.status is not a status");
    expect(() => new shop.order(store, "second", { totl: 1 } as object)).toThrow("shop:order has no totl");
    expect([...store.all()]).toEqual(all);
    expect(one.ordered_in).toEqual([order]);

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
    const two = new shop.item(store, "IT-2");
    refused("type", () => { loose["order"]!["placed_by"] = one; }, "first.placed-by takes no shop:item");
    refused("type", () => { order.placed_by = "IT-1"; });
    refused("type", () => { loose["order"]!["items"] = [two, ana]; });
    refused("argument", () => { loose["order"]!["items"] = [two, "IT-9"]; });
    refused("argument", () => order.items.add(new shop.item(other, "IT-1")), "shop:item IT-1 is of another store");
    refused("argument", () => store.delete(new shop.item(other, "IT-3")));
    expect([order.placed_by, [...order.items], two.ordered_in]).toEqual([ana, [one], []]);

    // an int no number holds exactly is refused, not rounded
    store.load({ ir: "dd-ir/0", instances: [{ kind: "shop:order", name: "big", attributes: { total: 0 } }] });
    store.load('{"ir": "dd-ir/0", "instances": [{"kind": "shop:order", "name": "bigger", "attributes": {"total": 9007199254740993}}]}');
    refused("type", () => store.find(shop.order, "bigger")!.total, /past the ints/);

    expect(() => Reflect.construct(shop.ShopStore, [])).toThrow("ShopStore is opened with ShopStore.open");
    expect(() => store.find(Date as never, "ana")).toThrow("Date is no kind of a domain");
  });

  test("loads a document whole or not at all", async () => {
    const store = await shop.ShopStore.open(wasm);
    const ana = new shop.customer(store, "ana");
    const item = { kind: "shop:item", name: "IT-7" };
    for (const document of ["{", "", { instances: [] }, { ir: "dd-ir/0" }, { ir: "dd-ir/0", instances: [item, { name: "x" }] }])
      refused("document", () => store.load(document));
    refused("argument", () => store.load('{"ir": "dd-ir/0", "instances": [{"kind": "shop:item", "name": "\ud800"}]}'));
    refused("exists", () => store.load({ ir: "dd-ir/0", instances: [item, { kind: "shop:customer", name: "ana" }] }));
    refused("abstract", () => store.load({ ir: "dd-ir/0", instances: [item, { kind: "shop:party", name: "p" }] }));
    expect([...store.all()]).toEqual([ana]);

    // beside what the store holds, and naming it; an instance of a kind the domain does not declare is an Entity
    store.load({ ir: "dd-ir/0", instances: [{ kind: "shop:order", name: "first", refs: { "placed-by": ["ana"] } }, { kind: "shop:ghost", name: "g" }] });
    expect(store.find(shop.order, "first")!.placed_by).toBe(ana);
    const ghost = [...store.all()][2]!;
    expect([ghost.constructor, ghost.$kind, ghost.$name]).toEqual([Entity, undefined, "g"]);
    // many instances, past the memory the module starts with
    store.load({ ir: "dd-ir/0", instances: Array.from({ length: 30000 }, (_, i) => ({ kind: "shop:item", name: `IT-${i}`, attributes: { price: i } })) });
    expect([store.find(shop.item, "IT-29999")!.price, ana.$name]).toEqual([29999, "ana"]);
  });

  test("checks when asked, each finding with its entity", async () => {
    const store = await shop.ShopStore.open(wasm);
    expect(store.check()).toEqual([]);
    const order = new shop.order(store, "first"), item = new shop.item(store, "IT-1", { price: 1 });

    // an order may lack its customer until a check is asked for
    const found = store.check();
    expect(found.map((f) => f.code)).toEqual(["E-MULTIPLICITY", "E-ORDER-NO-CUSTOMER", "H-ITEM-UNSOLD"]);
    expect(found[1]).toEqual({
      code: "E-ORDER-NO-CUSTOMER", severity: "error", message: "first is placed by no customer", subject: "shop:first",
      entity: order, location: undefined, fails: true, apart: false,
    });
    expect([found[1]!.entity === order, found[2]!.entity === item, found[2]!.fails, found[2]!.apart]).toEqual([true, true, false, true]);

    // mended through the finding's own entity, and broken again by a deletion
    const ana = new shop.customer(store, "ana"), broken = found[1]!.entity;
    if (!(broken instanceof shop.order)) throw new Error("the finding is about an order");
    broken.placed_by = ana;
    broken.items.add(item);
    expect(store.check()).toEqual([]);
    expect(store.report()).toBe('{\n  "findings": []\n}\n');
    store.delete(ana);
    expect(store.check().map((f) => [f.code, f.entity])).toEqual([["E-ORDER-NO-CUSTOMER", order], ["N-REF-OPEN", order]]);

    // the document is of what the store holds now, whoever checked and when
    new shop.customer(store, "ana");
    expect(store.report()).toBe('{\n  "findings": []\n}\n');
    const unchecked = await shop.ShopStore.open(wasm);
    new shop.order(unchecked, "first");
    expect(unchecked.report()).toContain("E-ORDER-NO-CUSTOMER");
  });

  test("the shop's instances find what dd check finds, byte for byte", async () => {
    const expected = readFileSync(fixture("shop.findings.json"), "utf8");  // test_python_face holds it to dd's engine
    const store = await shop.ShopStore.open(wasm);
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
    expect([bo.entity, bo.location]).toEqual([store.find(shop.customer, "bo"), { file: "shop.dd", line: 5 }]);
    (bo.entity as shop.customer).since = "2026-02-01";
    expect(store.check().length).toBe(found.length - 1);
  });

  test("opens from a response with nothing Node alone has", async () => {
    const store = await shop.ShopStore.open(Promise.resolve(new Response(new Uint8Array(bytes))));
    new shop.item(store, "IT-1");
    expect(store.check().map((f) => f.code)).toEqual(["E-ATTR-MISSING", "H-ITEM-UNSOLD"]);
    await expect(shop.ShopStore.open(new Response(null, { status: 404, statusText: "Not Found" }))).rejects.toThrow("the module: 404 Not Found");

    expect([...(await shop.ShopStore.open(bytes)).all()]).toEqual([]);  // as a file read in Node gives them

    // every name the modules read that is not the language's own: each is a browser's too
    const program = ts.createProgram(["shop.js", "dd_face.js"].map((f) => fileURLToPath(new URL(f, face))), {
      allowJs: true, checkJs: true, noEmit: true, noImplicitAny: false, types: [], lib: ["lib.es2022.d.ts"], target: ts.ScriptTarget.ES2022, module: ts.ModuleKind.ES2022,
    });
    const names = ts.getPreEmitDiagnostics(program).map((d) => /^Cannot find name '(\w+)'/.exec(ts.flattenDiagnosticMessageText(d.messageText, " "))?.[1]);
    expect(new Set(names.filter((name) => name !== undefined))).toEqual(new Set(["TextEncoder", "TextDecoder", "WebAssembly", "performance"]));
  }, 60000);
});
