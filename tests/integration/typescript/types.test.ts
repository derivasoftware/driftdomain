// The generated types as a consumer's compiler reads them, strict and with the library's own files checked (DS-1367).
import { readdirSync, readFileSync } from "node:fs";
import { fileURLToPath } from "node:url";
import ts from "typescript";
import { describe, expect, test } from "vitest";

const here = fileURLToPath(new URL(".", import.meta.url)), built = fileURLToPath(new URL("../../../build/typescript/", import.meta.url));
const options: ts.CompilerOptions = {
  strict: true, noEmit: true, skipLibCheck: false, exactOptionalPropertyTypes: true, noUncheckedIndexedAccess: true, noImplicitOverride: true,
  noPropertyAccessFromIndexSignature: true, target: ts.ScriptTarget.ES2022, module: ts.ModuleKind.NodeNext,
  moduleResolution: ts.ModuleResolutionKind.NodeNext, types: [],
};
/** What the compiler says of the files, each where it is said. */
const said = (files: string[], more: ts.CompilerOptions = {}): string[] =>
  ts.getPreEmitDiagnostics(ts.createProgram(files, { ...options, ...more })).map((d) => {
    const line = d.file && d.start !== undefined ? d.file.getLineAndCharacterOfPosition(d.start).line + 1 : 0;
    return `${d.file?.fileName.split("/").pop() ?? ""}:${line} ${ts.flattenDiagnosticMessageText(d.messageText, " ")}`;
  });

describe("the generated types", () => {
  test("the types of every domain are read by the compiler", () => {
    const faces = readdirSync(built).filter((f) => f.endsWith("_generated")).map((f) => `${built}${f}/typescript/${f.slice(0, -"_generated".length)}.d.ts`);
    expect(faces.length).toBe(20);
    expect(said(faces, { lib: ["lib.es2022.d.ts", "lib.dom.d.ts"] })).toEqual([]);
    // and this suite, with Node's types, as a consumer in Node
    expect(said(["shop.test.ts", "goldens.test.ts"].map((f) => here + f), { types: ["node"], skipLibCheck: true })).toEqual([]);
  }, 60000);

  test("what the domain does not declare is refused at its line", () => {
    const wrong = readFileSync(`${here}mistakes.ts`, "utf8").split("\n").flatMap((line, i) => (line.endsWith("// refused") ? [i + 1] : []));
    const refused = said([`${here}mistakes.ts`], { lib: ["lib.es2022.d.ts", "lib.dom.d.ts"] }).map((d) => Number(/:(\d+) /.exec(d)![1]));
    expect(wrong.length).toBe(16);
    expect([...new Set(refused)]).toEqual(wrong);
  }, 60000);
});
