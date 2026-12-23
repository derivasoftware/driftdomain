# driftdomain

dd turns a domain written in `.dd` into code a host tool compiles in and runs in process, over its own model:

1. `dd read` (C++, on driftcore) reads a domain's `.dd` files into one dd-ir/0 document.
2. `python -m driftdomain.ir` writes the domain's C++ from it: a struct per entity, an enum class per enum, a store
   with a table per relation, and every free check, rule and check of the domain.
3. `python -m driftdomain.ir.dsgenerator` writes the same checks in a host's own shapes; ds hosts DriftSpec's domain
   this way.
4. With a C layer over the store, the same domain has faces for other languages: Python and TypeScript.

The generated code compiles against `drift::dd::store`, header only, in `runtime/include/drift`. The wheel ships the
`dd` command, the domains, the mappings, that runtime and the generators. The sections below follow those steps.

The [releases](https://github.com/derivasoftware/driftdomain/releases) hold driftdomain's wheel for Windows and for Linux;
[docs/windows.md](docs/windows.md) goes from there to a wheel of your own domain, used from Python. The DS-nnnn beside a
change are deriva's own work items.

October's spike (last section) is another Python face:
it reads a domain from `ds export`, not from `.dd`, has no tests and is not part of the design.

## The metadomain on driftcore (DS-598)

A C++ library and CLI read the metadomain's `.dd` files through driftcore and check the domains they
declare:

- `grammar/`: the `.dd` tree-sitter grammar, copied unchanged from the PoC (`spike/dd-poc-syntax`, `syntax/grammar`).
- `drift::dd::DdLanguage`: that grammar as a driftcore `parse::Language`.
- `drift::dd::Reader`: a domain's `.dd` files read into one dd-ir/0 document, the PoC's reader (`dd_read.py domain`) in
  C++, the same document key for key, with where each declaration is written added last in it (DS-1328): `location:
  {file, line, end_line}` on every entity, trait, enum, attribute, ref, rule and case of a diagnostic, its file named under
  the folder the files share. `dd check` and `dd scene` place each rule by it.
- `drift::dd::Engine`: the PoC's engine (`spike/dd-engine`) moved behind the reader: the free checks, the rules and
  the domain's checks over a dd-ir/0 instance document, the same findings byte for byte, each made by driftcore's
  catalogue of the codes the domain declares (`finding::CodeId`). A domain that prints one code with two severities
  is refused. It serves `dd meaning`, `dd facts` and the tests, which hold each generated face to it.
- `dd read [--clauses] FILE.dd|DIR ...`: the document on stdout; with `--clauses`, each case of a diagnostic also carries its clauses
  as written, `"clauses": [[word, text], ...]` (DS-1374).
- `dd check DOMAIN.json|FILE.dd|DIR`: the domain alone, its rules, the names its logic reads (DS-1379) and those
  that would be one in the generated code (DS-1392). Exits 1 on an error, 2 when it cannot read the domain, else 0. It
  takes no instances: what a domain's diagnostics find in its instances, its generated code says.
- Instances are a dd-ir/0 document in JSON, or
  written in .dd files (a file, or a folder of them; a bare kind is the loaded domain's; an instance may be named by its
  path as ds names an entity, `shop@store::Order`, and a ref names a path bare or with its domain; another spec's id is written with its domain first,
  `driftspec:alpha:REQ-00001-1`, and `alpha:REQ-00001-1` alone is of the domain alpha, DS-957). `dd read --instances`
  writes those of a domain's folder as that document. A generated `dd_check DOCUMENT` writes the
  findings on stdout, `{"findings": [...]}`, those of a
  severity the domain declares `kept-apart` after them under `"coverage"`. Exits 1 after writing them when a finding's
  severity fails the check (one the domain declares `fails`, or `error` when it declares none), as `ds check` does;
  2 when it refuses the document; else 0 (DS-963).

```bash
cmake -S . -B build -DFLEET_GIT=https://github.com/derivasoftware -DFLEET_PINNED=ON
cmake --build build && ctest --test-dir build
```

The two definitions take driftcore, and the driftspec domain the tests read, from GitHub at the commits this repository
pins (`cmake/fleet.cmake`); without them, deriva's own GitLab is asked. `-DFETCHCONTENT_SOURCE_DIR_DRIFTCORE=<checkout>`
builds against a local copy. `.github/workflows/build.yml` builds and tests on Linux and on Windows (MSVC).

## A domain seen live (DS-1327)

`dd-live serve <folder> [--port 4747] [--open]` serves a folder of `.dd` files in driftcore's live viewer
(`drift_core.live`, the server `driftspec-live` also runs): the page is `dd scene`'s, it reloads on every save, and a
`.dd` that does not parse is told on the page while the session keeps watching. A file that opens a `domain` block is
the domain's; any other `.dd` file in the folder is an instance file, and the page shows at their lines what the domain's
own wheel finds in them (DS-1379). Selecting a box takes the reader to its declaration in the `.dd`, at the place `dd read`'s
document gives it. The other commands
(`focus`, `note`, `highlight`, `clear`, `selection`, `state`, `mcp`) are the session's, as `driftspec-live`'s are.

```bash
dd-live serve tests/fixtures/reader/domain-driftspec/input --port 4747
```

The rules of the design are listed beside the diagnostics, each with what breaks it, and each
breach counts among the page's findings: `dd check` decides them with no data.
A diagnostic speaks of the data, so it says nothing until the domain's wheel runs it: install that wheel beside
driftdomain (`driftdomain_wheel`, DS-1365), and `dd-live` runs its module over the folder's instances on every save. It
looks for the module called as the domain; `--module NAME` names another. With none installed the diagnostics are shown
as not run, with the warning `wheel-missing`; so they are when the one installed was generated from another version of the
domain, with the warning `wheel-other`: build it again. `dd read --instances` writes the document of instances a generated store loads, and `dd scene --instances
PATH --findings PATH` draws what its `findings_json` writes.

dd is a client of itself too (DS-1204): `dd read --as domains/driftdomain DOMAIN...` writes any domain as instances of dd's
own, which describes the language, and the wheel of `domains/driftdomain` finds what is wrong in that design. What dd's
domain does not describe is refused where it is written. `tools/read_itself.py` holds every domain here to it, as the
self-client job does.

The wheel installs the `dd-live` script and carries `drift_core` beside `driftdomain`; in a checkout,
`python -m driftdomain.live` runs it with `build/dd` and the `drift_core` the build copies into `build/python`.

### Where to press

The bar at the foot of the page opens on *diagnostics*.

- **How a diagnostic is implemented.** *diagnostics* lists each one with its code, what it means, its severity, its
  `for`, `where`, `never` or `holds` and its `message` as its `.dd` writes them, its `fix`, and what it found. The place
  under its card (`logic.dd:18`) opens that line. A code with no case has no logic to show: *the tool tells it*.
- **What one entity is held to.** Press the entity: its card's *diagnostics* and *rules* tabs list those that apply to
  it. The *logic* perspective lists them inside every box, those of a base or a trait closed by its name.
- **Why something was found.** Press it in *findings*: the diagnostic or the rule it is of opens.
- **A code you know.** Search it with the magnifier: it finds diagnostics and rules, as it finds entities.
- **The rules of the design.** *rules* lists the domain's own with their logic; dd's own, which every domain keeps, are
  folded in one line below them.

A domain declares this page in its scene, and driftcore's viewer draws what is declared (REQ-01827-1).

## How a domain's scene looks: `style` (DS-1336)

A `.dd` file may hold `style` blocks at its top, beside its domains, traits, layers and instances: the presentation
layer's rules of the domain's own scene, in driftcore's rule language, the one ds's blocks use. dd reads none of the
rules: `dd read`'s document keeps each block whole under `"styles"`, with its file and the line of its brace, and
`dd scene` hands them to driftcore as the design's layer, which places the scene by them. A rule driftcore cannot
read is left out with `warning: FILE:LINE: …` on the error stream of `dd read` and `dd scene`, which end as they
would without it; `dd scene` also warns of a rule that matches nothing.

```
style {
  tag derived: italic                       // the derived refs in italics
  id driftspec:views: layout collapsed      // a module folded to its header
  link role contract: color #4f8f7a, dash 5 4
}
```

## How a domain's instances look in its tool: `drawn` (DS-1353)

An entity may hold one `drawn` block: how its instances are drawn, by default, in the tool built on the domain (how
ds draws a requirement, how dd draws an entity). Its fields are written as an instance's, one per line, keyed by the
properties of driftcore's rule language; a colour is a token of the viewer's palette, as a name, or `#rrggbb`, as a
string; a flag `true` or `false`; a dash a list of numbers. An entity with no block takes its nearest ancestor's,
field by field.

```
entity requirement : static "what the system or a module promises" {
  trait common.lifecycle
  drawn {
    letter: R
    chip: REQ
    accent: hue-7          // or "#c0392b"
  }
}
```

`dd read` keeps each block in its entity, under `"drawn"`, with its file and line, and reads each field as driftcore
reads a rule of a tool's layer: a block it cannot take (an unknown property, a token the palette does not hold, a
literal that is not `#rrggbb`, a key twice, a second block) refuses the domain at the field's line, as a file that does
not parse does, so every generation fails with it. `python -m driftdomain.ir.lookgenerator` writes a domain's blocks
as a tool's layer, `SceneLooks::domain()`: one source per block at its `.dd` file and line, so the viewer's hover names
where a default look is changed. A design retouches it with its `style` blocks, which win.

dd draws its own instances so: the metadomain's blocks (`domains/driftdomain/kinds.dd`) are `src/dd/SceneLooks.cpp`,
generated and checked in, and dd keeps no layer written by hand. After a change of the metadomain or of the generator:

```bash
cmake --build build --target dd && python tools/regenerate.py --write && python tools/regenerate.py
```

The `regenerate` job runs `tools/regenerate.py` with the wheel the pipeline built, and fails when a byte differs.

## A domain's concepts and its groups: `concept` and `tag` (DS-1376)

A domain is a dictionary of concepts, and who writes it says which entities are its concepts and which are utilities:
the word `concept` in the entity's header marks one. A `tag` is a semantic group, declared once with what it groups;
`tags` says the groups an entity is in, concept or not. Groups overlap, where a module is a namespace. Neither the mark
nor the groups are inherited.

```
domain shop {
  tag sales "what a customer sees"
  tag stock "what the warehouse counts"

  entity item : static concept "a thing on sale" {
    tags sales, stock
    attribute price: int
  }
}
```

`dd read` gives the mark as `"concept": true` and the groups as `"tags"`, in the entity and, with their meaning, in the
domain; `dd scene` gives both as tags of the entity's node, so a style picks them (`tag sales: accent hue-3`). A group
no `tag` declares, one written twice, and one named as a word dd writes in its scene (`syntax`, `derived`, `layer`,
`perspective`, `concept`) refuse the domain where they are written.

Three rules of the metadomain (`domains/driftdomain/rules.dd`) speak of every domain's concepts: one has a meaning
written, inherits from no other concept, and some diagnostic is about it. They are warnings: `dd check`, `dd read` and
`dd scene` tell them on the error stream and end as they would without them. Two more, of severity error, refuse the
domain: a ref names entities, never a trait, which no instance is, and an entity's base is an entity (DS-1204).

## A domain's rules, diagnostics and definitions (DS-1379)

The same language of logic, DriftSpec's, speaks on two planes. A `rule` is about the domain's design, what its `.dd`
declares; a `diagnostic` is about the instances written with that domain, and is what its generated code finds.

```
domain shop {
  tag test "what the tests write"

  definition reaches(a, b) {
    title: Following refs, a comes to b
    if a items r, r target b
    if a items r, r target m, reaches(m, b)
  }

  rule never-to-test {
    title: A requirement is never linked to a test
    for ref r in requirement
    never r target x, x tagged test
  }

  diagnostic W-UNPAID : warning "an order nobody paid" fix "pay it" {
    for order o
    where o.total > 0
    holds o paid-by p
    message "{o} is not paid"
  }
}
```

- **`rule NAME`** takes `title:`, `severity:` (`error`, the default, or `warning`), `rationale:`, `note:`, then `for`,
  `where` and one of `holds` or `never`. Its kinds are the metadomain's (`module`, `entity`, `trait`, `enum`,
  `attribute`, `ref`, `tag`, `diagnostic`), its relations `base`, `items`, `target`, `tagged` and `about`, what is
  inherited followed. driftcore's evaluator decides it.
- **`dd check DOMAIN`**, with no instances, decides the rules and tells every name the domain's logic reads that does not
  exist, each as `FILE:LINE`. A broken error exits 1; a broken warning is told and passes.
- **`diagnostic CODE : SEVERITY "what it means"`** declares a code, with `fix` and `note`, and in its body a case:
  `for`, `where`, `holds` or `never` in the same literals, over the domain's entities or traits, its refs as relations
  and its attributes as fields; the functions of the language (`count`, `written`, `unknown`...) are terms and literals.
  With no claim, each binding that passes `where` is a finding. `values`, `report at`, `place at`, `binds` and `message`
  say how the finding is told. `diagnostic CODE { ... }` adds a case to a code declared elsewhere in the domain, and one
  with no body is a code the tool reports itself.
- **`definition NAME(a, b)`** names what several of them share, with a case under each `if`; it may apply itself, never
  under a `not`. A rule applies it over the design and a diagnostic over the instances.
- **`severity`** declares the levels of a domain; one that declares none has `error`, which fails, `warning`, and `info`,
  kept apart. A level the domain does not have refuses it where it is written.

A value of an enum is written bare, in a list too: `where x.state in [draft, review]`.

`code` and `check`, which `diagnostic` replaces, are no longer read: a `.dd` that writes one is refused at the word, with
the `diagnostic` to write instead.

## dd's own language in .dd (DS-1331)

`domains/driftdomain` is the metadomain: the `.dd` language described in `.dd`, one file per module (files, kinds,
relations, logic, catalogue, presentation, instances). Each kind is a construct of the grammar, named as
`grammar/grammar.js` names it with `-` for `_` (`severity_row` is `severity-row`); each field the grammar gives a
construct is an attribute or a ref of the same name, and what a construct holds are its `contains` refs. The rule
language's expressions, a type, a multiplicity and a meaning are text. `test_metadomain` holds it to the grammar's
node types both ways, so a construct added to the grammar needs its kind here.

A domain can be written as its instances; the kinds are the language's keywords, so each is written with its domain
(`tests/fixtures/metadomain/shop.dd`):

```bash
dd read domains/driftdomain
dd check domains/driftdomain
dd-live serve domains/driftdomain
```

## The domain generator (DS-966)

A domain as C++ a tool compiles against: `python -m driftdomain.ir <domain.ir.json> --out <dir>` (Python, the standard
library only, in `src/driftdomain/ir`) writes a struct per entity, an enum class per enum, and a store with a relation
table per ref, the free checks and every rule and check of the domain, and `dd_check.cpp`. In CMake:

```cmake
include(driftdomain_generate)   # cmake/driftdomain_generate.cmake
driftdomain_generate(my_domain DD domains/my)            # read by dd; or IR my.ir.json
target_link_libraries(my_tool PRIVATE my_domain)          # and my_domain_check <instances.json> prints the findings
```

Each generated file opens naming driftdomain's version, the generator, the domain and its revision (`REVISION`), and is
formatted with clang-format when `DRIFTDOMAIN_CLANG_FORMAT` names one (found on the PATH; driftdomain's
`.clang-format`). `tests/integration/drift/dd/generated` holds the generated code to the PoC engine's findings, byte
for byte; `tests/unit/python` tests the generator (`python -m pytest tests/unit/python`). The generated code compiles
against `drift::dd::store`, its runtime, header only in `runtime/include` (on the library's include path).

### One name in every language (DS-1392)

A concept is called in the generated code as in the `.dd`, letter by letter, whatever the language: what `entity
order-line` or `entity OrderLine` writes is what C++, C, Python and TypeScript have. Its module and its domain are left
out, and `-`, which no language takes in a name, is `_`:

| In the `.dd` | C++ | C | Python | TypeScript |
|---|---|---|---|---|
| `entity order-line`, in `module orders` | `shop::order_line` | `SHOP_KIND_order_line` | `shop.order_line` | `order_line` |
| `enum status { on-hold }` | `shop::status::on_hold` | `"on-hold"` | `shop.status.on_hold` | `"on-hold"` |
| `attribute unitPrice` | `unitPrice` | `SHOP_FIELD_unitPrice` | `unitPrice` | `unitPrice` |
| `ref placed-by` | in the store | `SHOP_REF_placed_by` | `placed_by` | `placed_by` |
| `attribute class` | `class_` | `SHOP_FIELD_class_` | `class_` | `class_` |

- **A word that one of the languages keeps for itself takes a `_` in all of them** (`class`, `import`, `None`,
  `function`, `constructor`), as does an entity or an enum called as a class every module has (`Store`, `Entity`, `Refs`,
  `Finding`), as a type of TypeScript's (`string`) or as `text`, C++'s function that writes an enum's value. `src/driftdomain/ir/names.py` holds the words.
- **Two names that would be one are refused** by `dd check`, at their line, and by the generator before it writes: two of
  the entities and enums read together, whatever their module, domain and case; two members of an entity, those it
  inherits with them; two values of an enum.

  ```
  error: stock.dd:4: one-name: entity stock.item and entity orders.item (orders.dd:9) are both item in the generated code; rename one
  ```
- **What a document or a finding says does not change**: an instance's kind is `shop:orders.order-line` and an enum's value
  `on-hold`, as written.
- **Coming from a version before this rule**: run `dd check` over the domain and rename what it refuses; to have
  `OrderLine` in the code, write it so in the `.dd`, and in its instances; then change the names, and the `#include`s, in
  the code that uses the faces, where the compiler or the type checker points at each. A `pickle` kept from before names
  the old class, and is made again.

### Its C layer (DS-1363)

With `C_API <prefix>` the domain also gets a C layer over its store, for faces in other languages: the header
`<prefix>.h`, in C99, and the shared library `my_domain_c`, which gives no symbol but the header's functions.

```cmake
driftdomain_generate(my_domain DD domains/my C_API my)
target_link_libraries(my_tool PRIVATE my_domain_c)        # from C, or anything that calls C
```

```c
my_store* s = my_open();
my_entity order = 0, ana = 0;
size_t count = 0;
my_finding finding;
if (my_load(s, json, size) != MY_OK) puts(my_error(s));    /* a dd-ir/0 document: all of it, or none */
my_create(s, MY_KIND_Order, "first", 5, &order);
my_set_int(s, order, MY_FIELD_total, 12);                  /* MY_E_TYPE when the field takes no int */
my_find(s, MY_KIND_Customer, "ana", 3, &ana);              /* 0 when there is none */
my_add(s, order, MY_REF_placed_by, ana);
my_check(s, &count);                                       /* what the domain's diagnostics find */
for (size_t i = 0; i < count; ++i)
  if (my_finding_at(s, i, &finding) == MY_OK) puts(finding.message.data);  /* finding.entity: the one it is about */
my_close(s);
```

- **The store owns the data.** The caller frees nothing but the store. A text it gives lasts until the next call that
  writes or checks; a finding's texts, until the next check.
- **`my_finding_at` gives the last check's findings, `my_findings_json` those of now** (DS-1381). The first stay while the
  store is mended, so a loop over them may write. The second checks first when nobody has, or when something was written
  since, and then `my_finding_at` gives what that check found.
- **A value may cross whole, whatever its type** (DS-1373): `my_value` says its type and holds it, a list's or a map's
  members each a value too. `my_get` and `my_set` read and write a field so, `my_create_with` makes an entity with its
  fields, whole or not at all, and `my_load_value` takes a document as values. A text `my_get` gives is the store's own;
  the members of a list or a map last until the next `my_get`.
- **`my_writes` is the address of a count** that moves with every call that may change what a read gives: what a caller
  read stands while the count does.
- **`my_copy` gives another store** with the same entities at the same numbers. `my_save` writes the store as a text for
  `my_restore` alone, which reads it into an empty store, in this process or another.
- **An entity is a number**, never given to another: once deleted, every call refuses it. A ref that named it keeps the
  name, and `check` says it names nothing.
- **Every call that can fail returns a status** and then changed nothing; `my_error` says why. No C++ exception leaves
  a call.
- **Types are checked when a value is written, the rest when `check` is asked for.** Findings are those of the
  generated `dd_check` over a document with the same instances in the same order.
- The constants of kinds, fields, refs and inverses change with the domain: compile against the header generated with the
  library.
- One thread at a time per store; two stores share nothing.
- It does not rename an entity or write the store out as a dd-ir/0 document. A deleted entity's place, some hundreds of bytes,
  is freed with the store.

`tests/fixtures/capi/shop` is a shop written as a domain, and `tests/integration/drift/dd/generated/shop_scenarios.c`
uses its layer from C.

### Its TypeScript face (DS-1367)

With `TYPESCRIPT` after the prefix, the domain also gets a face for TypeScript and JavaScript, in a browser and in Node:
its C layer built as WebAssembly, a module with a class per kind, and their types. It needs Emscripten (CI's is emsdk
7.0.0; source its `emsdk_env.sh`, or set `DRIFTDOMAIN_EMXX`).

```cmake
driftdomain_generate(my_domain DD domains/my C_API my TYPESCRIPT)   # the target my_domain_typescript
```

`my_domain_generated/typescript` is then whole, to be served or imported as it is, with no build step: `my.js`,
`my.d.ts`, `my.wasm`, and `dd_face.js` with its types, which every face shares.

```ts
import { Customer, Order, ShopStore } from "./shop.js";

const store = await ShopStore.open(fetch("shop.wasm"));        // in Node: ShopStore.open(await readFile("shop.wasm"))
store.load(json);                                              // a dd-ir/0 document: all of it, or none
const ana = store.find(Customer, "ana") ?? new Customer(store, "ana", { vip: true });
const order = new Order(store, "first", { placed_by: ana });
order.total = 12;                                              // a value of another type throws a Refusal
order.items.add("IT-1");                                       // an entity, or a name that may name nothing yet
for (const o of ana.orders) console.log(o.$name, o.status);
for (const f of store.check()) console.log(f.code, f.message, f.entity === order);   // what the domain's diagnostics find
store.delete(order);
```

- **An entity is a reference to its value in the store**, the same object each time it is given. Once deleted, using it
  throws.
- **Names are the `.dd`'s**, as in every language. What an entity has besides opens with a `$`, which no name of a `.dd`
  has: `$name`, `$kind` (`shop:order`) and `$store`. So an attribute may be called `name`, `kind` or `store`.
- The store's class is `<Prefix>Store` and what a new entity is given, `<entity>Fields`: the generator refuses an entity
  or an enum called so.
- **Any property may be `undefined`**: a store may be half made, and only `check` says what lacks. Assigning `undefined`
  takes a value back to its default or to none.
- **A list, a set or a map is given as a copy**: to change it, assign a new one. A ref to many is changed in place
  (`add`, `delete`, `clear`), or assigned whole from entities.
- **A refused call throws a `Refusal`**, from `dd_face.js`, with the C layer's status and its message, and changed nothing.
- **`check()` gives the findings of that moment**, an array that stays as it is; **`report()` gives those of now**, as dd
  check's document: it checks first when nobody has, or when something was written since.
- An int past what a number holds exactly (2^53) is refused when it is written and when it is read.
- **There is nothing to close**: a store is one instance of the module, freed with its object. To open many, compile the
  module once: `WebAssembly.compile`, then `open(module)`.

Its tests are a CMake project of their own, `tests/integration/typescript`, whose `CMakeLists.txt` says how to run them.

### Its Python module (DS-1364)

With `PYTHON <module>` the domain also gets a Python module over that layer: `<module>.abi3.so` (`<module>.pyd` on Windows) and its types,
`<module>.pyi`, in the build's folder `my_domain_python`. The file holds the store too, needs no other library, and one
build serves every CPython from 3.10 on.

```cmake
driftdomain_generate(my_domain DD domains/my PYTHON my)   # the target my_domain_python; needs Python.h
```

```python
import my

s = my.Store()
s.load(open("instances.json").read())       # a dd-ir/0 document, its text or a dict: all of it, or none
ana = my.Customer(s, "ana", vip=True)       # made whole or not at all
order = my.Order(s, "first", total=12, placed_by=ana)
order.items.add(my.Item(s, "IT-1"))
order.status = my.Status.paid               # or "paid"
del order.total                             # its default, or no value: it reads None
ana.orders                                  # an inverse: (<Order first>,)
s.find(my.Customer, "ana") == ana           # None when there is none
for f in s.check():                         # what the domain's diagnostics find
    print(f.code, f.severity, f.entity, f.message)
s.delete(ana)
```

- **An object is a reference** to what the store holds: two of one entity are equal, and what one writes the other reads.
  It keeps its store alive.
- **Names are the .dd's**, as in every language. An entity's name is its `name`; where its domain gives it an attribute
  called so, `name` is the attribute, and `str(entity)` the entity's name.
- **A ref that names one entity** is that entity or None; one that names many is a sequence with `add`, `remove` and
  `clear`. Both take a name too, which may name nothing yet: only what it names is read.
- **A list, a set or a map is read as a tuple, a frozenset or a read-only mapping**, and changed by assigning it. A date
  and a duration are texts.
- **An enum's values in a list or a set are the enum's**, as an attribute of the enum is (DS-1382): each equals its text, is
  given as either, and one the enum does not hold is refused. A frozenset has no order: `sorted` gives the one C, C++ and
  TypeScript give, the texts'.
- **A value read again is the same object** until something is written in the store, so reading costs what an attribute
  of a Python object does.
- **`check()` gives the findings of that moment**, a list that stays as it is; **`findings_json()` gives those of now**, as dd
  check's document: it checks first when nobody has, or when something was written since.
- **A store and its entities are copied and pickled** (DS-1373). `copy.copy` of an entity is one more reference to it;
  `copy.deepcopy` and `pickle` take its store with it, once for all the entities copied together. What a pickle holds is
  read by a module of the same domain.
- **A refusal is an exception** and changes nothing: `TypeError`, `ValueError`, or `ReferenceError` for a deleted entity.
- Threads may share a store: each call holds the GIL.

`tests/integration/drift/dd/generated/shop_scenarios.py` uses the shop's from Python.

### Its wheel (DS-1365)

`driftdomain_wheel` makes the domain one file pip installs. The project needs driftdomain installed and no checkout:
its wheel ships the CMake functions, dd, the generators and the headers.

```cmake
cmake_minimum_required(VERSION 3.24)
project(my LANGUAGES CXX)
find_package(driftdomain REQUIRED)
driftdomain_generate(my DD "${CMAKE_CURRENT_SOURCE_DIR}/my.dd" PYTHON my)
driftdomain_wheel(my VERSION 0.1.0)                       # also NAME, SUMMARY and NOTICES <file>...
```

```sh
pip install driftdomain-*-linux_x86_64.whl              # from the releases; on Windows, docs/windows.md
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DPython3_EXECUTABLE="$(which python)" \
  -Ddriftdomain_DIR="$(python -c 'from driftdomain.installed import Installed; print(Installed().cmake())')"
cmake --build build --target my_wheel                     # build/wheels/my-0.1.0-cp310-abi3-linux_x86_64.whl
```

- **One wheel serves every CPython from 3.10 on.** It carries its types, and the C++ library inside: it needs nothing
  else installed.
- **It runs where the C library is as new as where it was built**, as dd's own wheel: `linux_x86_64`, not manylinux.
  On Windows it is `win_amd64`, for any 64-bit Windows Python 3.10 runs on.
- The notices of what dd compiles into it go in it; the domain's own licence is given with `NOTICES`.

`tests/fixtures/capi/shop` is such a project, and the `domain-wheel` job builds its wheel, installs it alone in a new venv
and runs `tests/integration/wheel/shop_program.py` there.

## The driftspec domain, as ds's own C++ (DS-968)

DriftSpec's domain is driftspec's own (DS-1190): `domains/driftspec` in `.dd` (from the PoC, `spike/dd-poc-domains`
8416ef4) and `mappings/driftspec.json`, the orders it does not say (the Kind identities and a few kinds' parents), live
in the driftspec repository, with their history. driftdomain is their generator and keeps no copy. From them,
`python -m driftdomain.ir.dsgenerator` writes a module of the domain in ds's own shapes; from driftspec's root, where
`tools/regenerate.py --write` runs every generation:

```bash
dd read domains/driftspec > driftspec.ir.json
PYTHONPATH=<driftdomain>/src python -m driftdomain.ir.dsgenerator driftspec.ir.json --only artefacts \
  --class ArtefactChecks --codes W-REQ-NO-VERIFICATION,W-VER-NO-TEST --out . --mapping mappings/driftspec.json \
  --source domains/driftspec --revision <rev> --clang-format clang-format --style-file .clang-format
```

driftdomain's tests that are about ds's domain (the ds generator, the generated ds checks and their costs, the marks
parity) read it at the driftspec commit `driftspec.pin` names: a full sha, moved by hand in a driftdomain merge
request. The configure fetches the two paths alone (`cmake/driftspec_domain.cmake`), and the Python tests the same
(`tests/support/driftspec_domain.py`); a fetch that fails stops them, saying why. `-DDD_DRIFTSPEC_SOURCE=<driftspec>`
(or the environment variable for pytest) reads a driftspec checkout instead.

The two repositories pin each other, and neither is a build dependency of the other: driftspec's generated files name
the driftdomain revision that generated them, and driftdomain's tests name the driftspec commit they read. driftspec's
`regenerate` job decides whether ds's domain generates. A change that needs a new generator and a domain edit goes in
three steps: the generator, in a driftdomain merge request; then the driftspec merge request that edits the domain and
regenerates at that driftdomain; then `driftspec.pin` moves to that driftspec commit.

It writes `src/ds/model/MetamodelArtefacts.cpp` (`Metamodel::artefact()` and `Metamodel::appendArtefacts(k)`), and
`include/drift/ds/check/ArtefactChecks.hpp` with `src/ds/check/ArtefactChecks.cpp`: `ArtefactChecks::run(context, out)`
walks the model once and hands each entity to its kind's checks, one private member per code. The generated code
must cost no more instructions than the hand-written code it replaces, and its loops must not grow faster than
linearly (DS-953's rule). `tests/fixtures/dsgenerator` holds the files ds was built and proven with. The build regenerates
them, and `test_ds_artefacts` holds them to those files.

## October's spike: a Python face from `ds export` (2026-10-26)

A typed domain written in DriftSpec, generated as pure C++ with a Python face that behaves like the Pydantic models a
Python code base already uses. It reads `.ds`, not `.dd`, has no tests, and is not modelled in `design/`; what becomes
of it is DS-1180's. Its pieces:

- `src/driftdomain/{__main__,domain,cpp,binding,capi}.py`: its generator (`python -m driftdomain generate <design> --config driftdomain.toml --out <dir>`),
  reading the domain from `ds export`: `dataclass` and `enum` declarations, defaults
  (`= ...`), contracts (`[valid: not_blank]`, `[valid: positive]`), inheritance,
  private dict attributes (`- _x: dict<K, V>`) and hand-written methods.
- `runtime/`: `field_error.hpp` (pure C++), `capi.hpp` + `src_capi.cpp` (the CPython C API
  backend: owned references, the object layout, Pydantic's lax reading and its ValidationError)
  and `python.hpp` (the nanobind backend of the first spike).
- `cmake/driftdomain.cmake`: `driftdomain_add_module(<target> DESIGN <dir> CONFIG <toml> SOURCES <.cpp>...)`.

Generated per domain: `model.hpp` / `model.cpp` (structs, enums, equality, validation,
declarations of the hand-written methods) and its Python face: `module.cpp` with the
backend `capi` (the default: CPython C API written out, no binding library) or
`bindings.cpp` with `nanobind`. Construction, model_validate, model_dump, model_copy,
frozen, ==, hash, repr, properties, real inheritance (isinstance works).

Object layout (capi): [PyObject_HEAD][value*][a slot per field and property][the C++ value];
a field's Python value is built on its first read and kept in its slot.

## Licence

Apache License 2.0 ([`LICENSE`](LICENSE)), copyright 2026 ARGOSQA SLU (deriva). The third-party code compiled into what
driftdomain ships, and its licences, are listed in [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md).
