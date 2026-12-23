"""A domain's C layer: a plain C header and the functions behind it, over the generated store (DS-1363)."""
from __future__ import annotations

import re

from driftdomain.ir.edits import Edits
from driftdomain.ir.model import Model


class CLayer:
    """<prefix>.h and dd_c.cpp. The functions are the same for every domain, their names opening with the prefix; what a
    domain adds is its numbers: a constant per kind, field, ref and inverse. Each function hands its work to
    drift::dd::store::Live, which no C++ exception leaves (Live::run)."""

    # name, arguments after the store, what Live does with them
    CALLS = (
        ("Documents", (
            ("load", "const char* json, size_t size", "s.add(s.input(json, size));",
             "Adds every instance of a dd-ir/0 document, the JSON dd check reads; all of them, or none when it is refused."),
            ("load_value", "const {p}_value* document", "s.addDocument(drift::dd::store::Data::json(datum(s.need(document))));",
             "The same of a document given as a value: a map, as its JSON is an object."),)),
        ("Entities", (
            ("create", "{p}_kind kind, const char* name, size_t size, {p}_entity* entity",
             "s.need(entity) = 0;  // before the entity is made\n    *entity = s.create(kind, s.input(name, size));", "A new entity of the kind, its fields at their defaults."),
            ("create_with", "{p}_kind kind, const char* name, size_t size, const {p}_field* fields, const {p}_value* values, size_t count,\n"
             "    {p}_entity* entity",
             "s.need(entity) = 0;\n    if (count) s.need(fields), s.need(values);\n"
             "    *entity = s.create(kind, s.input(name, size), fields, reinterpret_cast<const drift::dd::store::Datum*>(values), count);",
             "A new entity with `count` of its fields, each given its value as {p}_set gives it: made whole or not at all."),
            ("delete", "{p}_entity entity", "s.erase(entity);",
             "Deletes the entity. A ref that named it keeps the name, which now names nothing: check says so."),
            ("find", "{p}_kind kind, const char* name, size_t size, {p}_entity* entity",
             "s.need(entity) = s.find(kind, s.input(name, size));",
             "The entity of the kind, or of one derived from it, with that name, bare or domain:name; 0 for none."),
            ("next", "{p}_kind kind, {p}_entity after, {p}_entity* entity", "s.need(entity) = s.next(kind, after);",
             "The first entity made after `after` (0: from the start) of the kind or of one derived from it (0: of any); 0 at\n"
             "    the end. `after` may have been deleted."),
            ("kind_of", "{p}_entity entity, {p}_kind* kind", "s.need(kind) = s.kindOf(entity);",
             "Its kind; 0 for a loaded instance of a kind the domain does not declare."),
            ("name_of", "{p}_entity entity, {p}_text* name", "text(s.need(name), s.nameOf(entity));", "Its name, without its domain."),
        )),
        ("Any field's value, whole. A get of a field with no value is {P}_E_ABSENT", (
            ("get", "{p}_entity entity, {p}_field field, {p}_value* value", "return s.give(entity, field, datum(s.need(value)));",
             "Its texts are the store's; the members of a list, a set or a map last until the next {p}_get or the next write."),
            ("set", "{p}_entity entity, {p}_field field, const {p}_value* value",
             "s.set(entity, field, drift::dd::store::Data::json(datum(s.need(value))));",
             "{P}_E_TYPE when the field takes no such value; a float takes an int too, a set a list."),
        )),
        ("Fields, one type a call. A get or a set of a type that is not the field's is {P}_E_TYPE; a get of a field with no value {P}_E_ABSENT", (
            ("get_text", "{p}_entity entity, {p}_field field, {p}_text* value",
             "text(s.need(value), s.template get<std::string_view>(entity, field));", "A text, a date, a duration, or an enum's value."),
            ("get_int", "{p}_entity entity, {p}_field field, int64_t* value", "s.need(value) = s.template get<std::int64_t>(entity, field);", ""),
            ("get_float", "{p}_entity entity, {p}_field field, double* value", "s.need(value) = s.template get<double>(entity, field);",
             "A float or a quantity."),
            ("get_bool", "{p}_entity entity, {p}_field field, int32_t* value", "s.need(value) = s.template get<bool>(entity, field) ? 1 : 0;", ""),
            ("get_json", "{p}_entity entity, {p}_field field, {p}_text* json", "text(s.need(json), s.json(entity, field));",
             "Any field's value as JSON; the text is written for this call and lasts until the next that gives JSON."),
            ("set_text", "{p}_entity entity, {p}_field field, const char* value, size_t size",
             "s.setText(entity, field, s.input(value, size));", ""),
            ("set_int", "{p}_entity entity, {p}_field field, int64_t value", "s.set(entity, field, drift::dd::store::Ojson(value));",
             "A float takes an int too."),
            ("set_float", "{p}_entity entity, {p}_field field, double value", "s.setFloat(entity, field, value);", ""),
            ("set_bool", "{p}_entity entity, {p}_field field, int32_t value", "s.set(entity, field, drift::dd::store::Ojson(value != 0));", ""),
            ("set_json", "{p}_entity entity, {p}_field field, const char* json, size_t size",
             "s.setJson(entity, field, s.input(json, size));", "Any field, its value written as in a document: how a list, a set or a map is set."),
            ("unset", "{p}_entity entity, {p}_field field", "s.unset(entity, field);", "Back to its default, or to no value."),
        )),
        ("The members of a list, a set or a map, read in place. Of a set or a map, sorted, reaching one walks to it", (
            ("size", "{p}_entity entity, {p}_field field, size_t* size", "s.need(size) = s.size(entity, field);", ""),
            ("item_key", "{p}_entity entity, {p}_field field, size_t at, {p}_text* key",
             "text(s.need(key), s.itemKey(entity, field, at));", "A map's key; empty for a list or a set."),
            ("item_text", "{p}_entity entity, {p}_field field, size_t at, {p}_text* value",
             "text(s.need(value), s.template item<std::string_view>(entity, field, at));", ""),
            ("item_int", "{p}_entity entity, {p}_field field, size_t at, int64_t* value",
             "s.need(value) = s.template item<std::int64_t>(entity, field, at);", ""),
            ("item_float", "{p}_entity entity, {p}_field field, size_t at, double* value",
             "s.need(value) = s.template item<double>(entity, field, at);", ""),
            ("item_bool", "{p}_entity entity, {p}_field field, size_t at, int32_t* value",
             "s.need(value) = s.template item<bool>(entity, field, at) ? 1 : 0;", ""),
            ("item_json", "{p}_entity entity, {p}_field field, size_t at, {p}_text* json",
             "text(s.need(json), s.itemJson(entity, field, at));", "Any member as JSON, as {p}_get_json; a record's one reading."),
        )),
        ("Refs and inverses", (
            ("add", "{p}_entity entity, {p}_ref ref, {p}_entity target", "s.relate(entity, ref, target);",
             "The ref names the target too; nothing when it did. {P}_E_TYPE when the ref takes no entity of its kind."),
            ("add_name", "{p}_entity entity, {p}_ref ref, const char* name, size_t size", "s.relate(entity, ref, s.input(name, size));",
             "The ref names an entity by its name, which may not be in the store yet."),
            ("remove", "{p}_entity entity, {p}_ref ref, {p}_entity target", "s.unrelate(entity, ref, target);", "Nothing when it did not name it."),
            ("remove_name", "{p}_entity entity, {p}_ref ref, const char* name, size_t size",
             "s.unrelate(entity, ref, s.input(name, size));", "How a name that names nothing is taken out."),
            ("clear", "{p}_entity entity, {p}_ref ref", "s.clear(entity, ref);", ""),
            ("targets", "{p}_entity entity, {p}_ref ref, {p}_entity* out, size_t room, size_t* count",
             "s.need(count) = s.targets(entity, ref, out, room);",
             "The entities the ref names, in the order written: the first `room` into `out`, how many there are into `count`."),
            ("sources", "{p}_entity entity, {p}_inverse inverse, {p}_entity* out, size_t room, size_t* count",
             "s.need(count) = s.sources(entity, inverse, out, room);",
             "The entities whose refs of that inverse name this one, in the order they were made, as {p}_targets gives them."),
        )),
        ("Check. {p}_finding_at gives the last check's findings, whatever is written after it; {p}_findings_json those of now", (
            ("check", "size_t* count", "s.need(count) = 0;\n    *count = s.check();",
             "Runs the free checks, the rules and the checks of the domain over the store as it stands: how many findings."),
            ("finding_at", "size_t at, {p}_finding* finding", "found(s, s.finding(at), s.need(finding));", "One of the last check's findings, in dd check's order. They stay while the store is mended; {P}_E_ARGUMENT before any check."),
            ("findings_json", "{p}_text* json", "text(s.need(json), s.findingsJson());",
             "The findings of what the store holds now, as the document dd check writes over the same data, byte for byte. When\n"
             "    nobody has checked, or something was written since, it runs {p}_check first, and {p}_finding_at gives what that found."),
        )),
        ("The store as an image, to carry to another process", (
            ("save", "{p}_text* image", "text(s.need(image), s.save());",
             "The store as one text, for {p}_restore alone to read; it lasts until the next call that gives JSON or an image."),
            ("restore", "const char* image, size_t size", "s.restore(s.input(image, size));",
             "Into a store that holds nothing, the entities of the one the image was saved of, at the same numbers."),
        )),
    )

    # a value's types, as drift::dd::store::Datum numbers them
    TYPES = (
        ("NONE", "None", "no value: what no field takes, and JSON's null in a record"),
        ("BOOL", "Bool", "as.truth, 0 or 1"),
        ("INT", "Int", "as.whole"),
        ("NATURAL", "Natural", "as.natural: an int past what as.whole holds, in a record"),
        ("FLOAT", "Float", "as.real: a float or a quantity"),
        ("TEXT", "Text", "as.text, size bytes: a text, a date, a duration or an enum's value"),
        ("LIST", "List", "as.items, size of them: a list or a set"),
        ("MAP", "Map", "as.items, twice size of them: each key, a text, then its value"),
    )

    STATUSES = (
        ("OK", "Ok", "done"),
        ("E_ARGUMENT", "Argument", "a null pointer, a number that names nothing, a name that is empty or no UTF-8, a value that is no JSON"),
        ("E_GONE", "Gone", "the entity is none of the store's: never made, or deleted"),
        ("E_MEMBER", "Member", "the entity's kind has no such field, ref or inverse"),
        ("E_TYPE", "Type", "a value, or a target, not of the type the field or the ref takes"),
        ("E_ABSENT", "Absent", "the field has no value"),
        ("E_EXISTS", "Exists", "the store holds an entity of that kind and name"),
        ("E_ABSTRACT", "Abstract", "no entity is of the kind, only of one derived from it"),
        ("E_AMBIGUOUS", "Ambiguous", "the target's name, written by the ref, names another entity"),
        ("E_DOCUMENT", "Document", "a text that is no dd-ir/0 instance document"),
        ("E_MEMORY", "Memory", "out of memory"),
        ("E_INTERNAL", "Internal", "a fault of the layer itself"),
    )

    def __init__(self, model: Model, prefix: str):
        if not re.fullmatch(r"[a-z][a-z0-9_]*", prefix):
            raise ValueError(f"{prefix} opens no C name: a prefix is lower case letters, digits and _, a letter first")
        self.model: Model = model
        self.prefix: str = prefix

    def files(self) -> dict[str, str]:
        """The layer's two files, by name."""
        return {f"{self.prefix}.h": self.header(), "dd_c.cpp": self.source()}

    def spelled(self, text: str) -> str:
        """The layer's text with the prefix in its places: {p} as it is, {P} in capitals."""
        return text.replace("{p}", self.prefix).replace("{P}", self.prefix.upper())

    def constants(self) -> dict[str, dict[str, int]]:
        """Each number the layer names a member by, 0 being none: a kind's is its place in the store, a field's and a
        ref's its name's in the key table, an inverse's its name's place. A kind of the first domain is named by its bare
        name, one of another domain with its domain first. Two names that C spells alike are refused."""
        keys = self.model.keys
        attributes = {a.name for k in self.model.order for a in k.own_attributes}
        refs = {r.name for k in self.model.order for r in k.own_refs}
        main = self.model.domains[0] if self.model.domains else ""
        tables = {
            "KIND": [(k.name if k.domain == main else k.qname, i) for i, k in enumerate(self.model.order)],
            "FIELD": [(n, i) for n, i in keys.items() if n in attributes],
            "REF": [(n, i) for n, i in keys.items() if n in refs],
            "INVERSE": [(n, i) for i, n in enumerate(Edits.inverses(self.model))],
        }
        out: dict[str, dict[str, int]] = {}
        for table, names in tables.items():
            spelt: dict[str, str] = {}
            out[table] = {}
            for name, number in names:
                constant = f"{self.prefix.upper()}_{table}_" + re.sub(r"[^A-Za-z0-9]", "_", name).upper()
                if spelt.setdefault(constant, name) != name:
                    raise ValueError(f"{spelt[constant]} and {name} are both {constant} in the C layer")
                out[table][constant] = number + 1
        return out

    def enumerators(self) -> str:
        """The constants, an enum per table; a table with none is left out."""
        parts = []
        for table, constants in self.constants().items():
            if constants:
                parts.append("enum {\n" + ",\n".join(f"  {name} = {number}" for name, number in constants.items()) + "\n};")
        return "\n\n".join(parts)

    def declarations(self) -> str:
        """Every function, under its section."""
        out = []
        for title, calls in self.CALLS:
            out.append(f"/* {title}. */")
            for name, arguments, _, says in calls:
                out.append((f"/** {says} */\n" if says else "") + f"{{P}}_API {{p}}_status {{p}}_{name}({{p}}_store* store, {arguments});")
        return "\n".join(out)

    def header(self) -> str:
        """The C header."""
        statuses = ",\n".join(f"  {{P}}_{name} = {i}" + f" /* {says} */" for i, (name, _, says) in enumerate(self.STATUSES))
        statuses = re.sub(r" (/\*[^\n]*\*/),\n", r", \1\n", statuses)
        types = "".join(f"  {{P}}_VALUE_{name} = {i}{',' if i + 1 < len(self.TYPES) else ''} /* {says} */\n" for i, (name, _, says) in enumerate(self.TYPES))
        text = f"""/* the C layer of {', '.join(self.model.domains)}, over its generated store
 *
 * A store holds the data; everything here reads and writes it there. An entity is a number, valid until it is deleted and
 * never given to another; 0 is none. A number of a kind, a field, a ref or an inverse is one of the constants below, which
 * change with the domain: compile against the header the library was generated with.
 *
 * Every call that can fail returns a status, {{P}}_OK or why not, and then changed nothing; {{p}}_error says it in words. No C++
 * exception leaves a call.
 *
 * A text given to a call is its bytes in UTF-8 and their count, read before the call returns. A text a call gives is the
 * store's, ends in a zero after its `size` bytes, and lasts until the next call that writes to the store or checks it,
 * unless said otherwise; the caller frees nothing but the store.
 *
 * A store serves one thread at a time; two stores share nothing. */
#ifndef {{P}}_H
#define {{P}}_H

#include <stddef.h>
#include <stdint.h>

#ifndef {{P}}_API
#if defined(__GNUC__)
#define {{P}}_API __attribute__((visibility("default")))
#else
#define {{P}}_API
#endif
#endif

#ifdef __cplusplus
extern "C" {{
#endif

typedef struct {{p}}_store {{p}}_store;
typedef uint32_t {{p}}_entity;
typedef int32_t {{p}}_kind;
typedef int32_t {{p}}_field;
typedef int32_t {{p}}_ref;
typedef int32_t {{p}}_inverse;
typedef int32_t {{p}}_status;

enum {{
{statuses}
}};

{self.enumerators()}

typedef struct {{p}}_text {{
  const char* data;
  size_t size;
}} {{p}}_text;

/** A value and its type, which says what of `as` to read. */
enum {{
{types}}};
typedef struct {{p}}_value {{
  int32_t type; /* one of {{P}}_VALUE_* */
  size_t size;  /* a text's bytes, a list's members, a map's keys; 0 of any other */
  union {{
    int32_t truth;
    int64_t whole;
    uint64_t natural;
    double real;
    const char* text;
    const struct {{p}}_value* items;
  }} as;
}} {{p}}_value;

/** What a check found. Its texts last until the next check, {{p}}_check or the one {{p}}_findings_json makes. */
typedef struct {{p}}_finding {{
  {{p}}_text code;
  {{p}}_text severity;
  {{p}}_text message;
  {{p}}_text subject; /* the entity's name, domain:name; empty when it is about none */
  {{p}}_text file;    /* where it is written, when located */
  int64_t line;
  {{p}}_entity entity; /* the entity it is about, 0 for none; it may have been deleted since */
  int32_t located;
  int32_t fails; /* its severity fails the check, as the domain declares */
  int32_t apart; /* its severity is kept apart: dd check lists it under coverage */
}} {{p}}_finding;

/** A new store, empty; NULL when there is no memory. {{p}}_close frees it and all it gave. */
{{P}}_API {{p}}_store* {{p}}_open(void);
{{P}}_API void {{p}}_close({{p}}_store* store);
/** Why the last call that failed on the store did; the store's, until the next that fails. */
{{P}}_API const char* {{p}}_error(const {{p}}_store* store);
/** Another store with the same entities at the same numbers, which shares nothing with it; NULL when there is no memory. */
{{P}}_API {{p}}_store* {{p}}_copy(const {{p}}_store* store);
/** Where the store counts the calls that may change what a read gives: while the count is what it was, so is what was read.
    It is there as long as the store. */
{{P}}_API const uint64_t* {{p}}_writes(const {{p}}_store* store);

{self.declarations()}

#ifdef __cplusplus
}}
#endif

#endif /* {{P}}_H */
"""
        return self.spelled(text)

    def source(self) -> str:
        """The functions behind the header."""
        held = "\n".join(f"static_assert({{P}}_{name} == static_cast<int>(drift::dd::store::Status::{status}));"
                         for name, status, _ in self.STATUSES)
        types = "\n".join(f"static_assert({{P}}_VALUE_{name} == static_cast<int>(drift::dd::store::Datum::{of}));" for name, of, _ in self.TYPES)
        bodies = "\n\n".join(
            f"{{p}}_status {{p}}_{name}({{p}}_store* store, {arguments}) {{\n"
            f"  return {{p}}_store::run(store, [&](auto& s) {{\n    {work}\n  }});\n}}"
            for _, calls in self.CALLS for name, arguments, work, _ in calls)
        text = f"""// the C layer of {', '.join(self.model.domains)}: each function over drift::dd::store::Live
#include "{{p}}.h"

#include <cstddef>
#include <new>
#include <string_view>

#include "dd_store.hpp"
#include "drift/dd/store/Live.hpp"

struct {{p}}_store : drift::dd::store::Live<dd_generated::Store> {{}};

{held}
{types}
// a Datum is read and written where the caller has a value
static_assert(sizeof({{p}}_value) == sizeof(drift::dd::store::Datum) && offsetof({{p}}_value, size) == offsetof(drift::dd::store::Datum, size) &&
              offsetof({{p}}_value, as) == offsetof(drift::dd::store::Datum, as));

static drift::dd::store::Datum& datum({{p}}_value& value) {{ return reinterpret_cast<drift::dd::store::Datum&>(value); }}
static const drift::dd::store::Datum& datum(const {{p}}_value& value) {{ return reinterpret_cast<const drift::dd::store::Datum&>(value); }}

static void text({{p}}_text& out, std::string_view value) {{ out = {{value.data() ? value.data() : "", value.size()}}; }}

static void found(const drift::dd::store::Live<dd_generated::Store>& s, const drift::dd::store::StoreFinding& f, {{p}}_finding& out) {{
  text(out.code, f.code);
  text(out.severity, f.severity);
  text(out.message, f.message);
  text(out.subject, f.subject);
  text(out.file, f.file);
  out.line = f.line;
  out.entity = static_cast<{{p}}_entity>(f.id + 1);
  out.located = f.located ? 1 : 0;
  out.fails = s.failing(f.severity) ? 1 : 0;
  out.apart = s.keptApart(f.severity) ? 1 : 0;
}}

{{p}}_store* {{p}}_open(void) {{
  try {{
    return new {{p}}_store;
  }} catch (...) {{
    return nullptr;
  }}
}}

void {{p}}_close({{p}}_store* store) {{ delete store; }}

const char* {{p}}_error(const {{p}}_store* store) {{ return store ? store->error() : "no store"; }}

{{p}}_store* {{p}}_copy(const {{p}}_store* store) {{
  try {{
    return store ? new {{p}}_store(*store) : nullptr;
  }} catch (...) {{
    return nullptr;
  }}
}}

const uint64_t* {{p}}_writes(const {{p}}_store* store) {{ return store ? &store->writes() : nullptr; }}

{bodies}
"""
        return self.spelled(text)
