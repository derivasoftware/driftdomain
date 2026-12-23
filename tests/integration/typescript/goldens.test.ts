// The engine's parcels domain through its TypeScript face (DS-1367): over each instance document of the domain's cases, the
// findings the engine gives, byte for byte, as test_c_layer_goldens.cpp holds the C layer built for the machine.
import { existsSync, readdirSync, readFileSync } from "node:fs";
import { describe, expect, test } from "vitest";

import { ParcelsStore } from "../../../build/typescript/parcels_generated/typescript/parcels.js";

const engine = new URL("../../fixtures/engine/", import.meta.url);
const text = (name: string): string => readFileSync(new URL(name, engine), "utf8");
// a case with no domain of its own is of the parcels
const cases = readdirSync(engine).filter((f) => f.endsWith(".instances.json")).map((f) => f.slice(0, -".instances.json".length))
  .filter((name) => name === "parcels" || !existsSync(new URL(`${name}.ir.json`, engine)));

describe("a golden domain from TypeScript", () => {
  test("the parcels domain finds what the engine finds over each of its documents", async () => {
    const module = await WebAssembly.compile(readFileSync(new URL("../../../build/typescript/parcels_generated/typescript/parcels.wasm", import.meta.url)));
    expect(cases.length).toBeGreaterThan(3);
    for (const name of cases) {
      const store = await ParcelsStore.open(module);
      store.load(text(`${name}.instances.json`));
      store.check();
      expect(store.report(), name).toBe(text(`${name}.findings.json`));
    }
  });
});
