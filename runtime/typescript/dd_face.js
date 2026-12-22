// What the TypeScript face of every domain shares (DS-1367): the domain's C layer, built as WebAssembly, called with
// JavaScript's values. The module generated for a domain defines its classes with define() and lists() here; its types
// are beside it. Nothing here is of a browser or of Node alone.

/** The C layer's statuses, each at its number. */
const STATUSES = ["ok", "argument", "gone", "member", "type", "absent", "exists", "abstract", "ambiguous", "document", "memory", "internal"];
const ABSENT = STATUSES.indexOf("absent"), GONE = STATUSES.indexOf("gone");

/** A call the store refused, which changed nothing. */
export class Refusal extends Error {
  constructor(status, message) {
    super(message);
    this.name = "Refusal";
    this.status = status;
  }
}

/** One instance of a domain's module: its memory, its functions by their C names without the prefix, one store open. */
class Layer {
  // where a call leaves what it gives (a finding, the largest, is 64 bytes) and where a short text is handed over
  static OUT = 64;
  static ROOM = 3 * 1024;
  static #encoder = new TextEncoder();
  static #decoder = new TextDecoder("utf-8", { ignoreBOM: true });
  #memory;
  #view;
  #call = {};
  #out;
  #text;
  #ids = 0;
  #idsRoom = 0;
  #store;

  constructor(instance, prefix) {
    const { memory, malloc, free, _initialize } = instance.exports;
    this.#memory = memory;
    this.#view = new DataView(memory.buffer);
    this.malloc = (size) => malloc(size) || this.#noMemory();
    this.free = free;
    for (const [name, call] of Object.entries(instance.exports)) if (name.startsWith(`${prefix}_`)) this.#call[name.slice(prefix.length + 1)] = call;
    _initialize();
    this.#out = this.malloc(Layer.OUT);
    this.#text = this.malloc(Layer.ROOM);
    this.#store = this.#call.open() || this.#noMemory();
  }

  static async open(source, prefix) {
    const given = await source;
    const response = typeof given?.arrayBuffer === "function" && "ok" in given;
    if (response && !given.ok) throw new Error(`${given.url || "the module"}: ${given.status} ${given.statusText}`.trimEnd());
    const module = given instanceof WebAssembly.Module ? given : await WebAssembly.compile(response ? await given.arrayBuffer() : given);
    // the C library's calls to a system: a clock, for the store times its checks; any other is not there (WASI's ENOSYS)
    let memory;
    const system = {
      clock_time_get(_clock, _precision, at) {
        new DataView(memory.buffer).setBigUint64(at, BigInt(Math.round(performance.now() * 1e6)), true);
        return 0;
      },
    };
    const imports = {};
    for (const { module: from, name, kind } of WebAssembly.Module.imports(module)) if (kind === "function") (imports[from] ??= {})[name] = system[name] ?? (() => 52);
    const instance = await WebAssembly.instantiate(module, imports);
    memory = instance.exports.memory;
    return new Layer(instance, prefix);
  }

  #noMemory() {
    throw new Refusal("memory", "out of memory");
  }

  /** The memory as it is: growing it leaves the last view with none. */
  get view() {
    if (this.#view.buffer !== this.#memory.buffer) this.#view = new DataView(this.#memory.buffer);
    return this.#view;
  }

  /** The call's status, `ok` or `allowed`; any other thrown as a Refusal. */
  try(allowed, name, ...given) {
    const status = this.#call[name](this.#store, ...given);
    if (status === 0 || status === allowed) return status;
    const at = this.#call.error(this.#store), end = new Uint8Array(this.#memory.buffer).indexOf(0, at);
    throw new Refusal(STATUSES[status] ?? "internal", this.#read(at, end - at));
  }
  do(name, ...given) {
    this.try(0, name, ...given);
  }

  /** What `work` gives of a text's place and size in the memory. */
  withText(text, work) {
    if (typeof text !== "string") throw new Refusal("argument", `a text was expected, not ${text === null ? "null" : typeof text}`);
    if (text.length * 3 <= Layer.ROOM) return work(this.#text, Layer.#encoder.encodeInto(text, new Uint8Array(this.#memory.buffer, this.#text, Layer.ROOM)).written);
    const bytes = Layer.#encoder.encode(text), at = this.malloc(bytes.length);
    try {
      new Uint8Array(this.#memory.buffer).set(bytes, at);
      return work(at, bytes.length);
    } finally {
      this.free(at);
    }
  }
  /** A name as withText gives a text; half a surrogate pair, which UTF-8 cannot write, is refused, not replaced. */
  withName(name, work) {
    if (typeof name === "string" && /\p{Surrogate}/u.test(name)) throw new Refusal("argument", "a text that is no UTF-8");
    return this.withText(name, work);
  }

  #read(at, size) {
    return Layer.#decoder.decode(new Uint8Array(this.#memory.buffer, at, size));
  }
  #textAt(at) {
    return this.#read(this.view.getUint32(at, true), this.view.getUint32(at + 4, true));
  }
  /** The number, or the text, the call leaves. */
  number(name, ...given) {
    this.do(name, ...given, this.#out);
    return this.view.getUint32(this.#out, true);
  }
  text(name, ...given) {
    this.do(name, ...given, this.#out);
    return this.#textAt(this.#out);
  }
  /** The text the call leaves, or undefined for a field with no value. */
  textIfAny(name, ...given) {
    return this.try(ABSENT, name, ...given, this.#out) === ABSENT ? undefined : this.#textAt(this.#out);
  }
  named(name, kind, text) {
    return this.withName(text, (at, size) => this.number(name, kind, at, size));
  }
  /** Whether the entity is in the store. */
  holds(entity) {
    return this.try(GONE, "kind_of", entity, this.#out) !== GONE;
  }
  /** The entities `name` (targets or sources) gives, by their numbers. */
  entities(name, entity, member) {
    let count = this.number(name, entity, member, this.#ids, this.#idsRoom);
    if (count > this.#idsRoom) {
      const room = Math.max(2 * count, 64), ids = this.malloc(4 * room);
      this.free(this.#ids);
      this.#ids = ids;
      this.#idsRoom = room;
      count = this.number(name, entity, member, ids, room);
    }
    return Array.from(new Uint32Array(this.#memory.buffer, this.#ids, count));
  }

  /** A finding as the header lays it out: five texts, then its numbers. */
  finding(place) {
    this.do("finding_at", place, this.#out);
    const at = this.#out, flag = (offset) => this.view.getInt32(at + offset, true) !== 0;
    const [code, severity, message, subject, file] = [0, 8, 16, 24, 32].map((offset) => this.#textAt(at + offset));
    return {
      code, severity, message, subject, entity: this.view.getUint32(at + 48, true), fails: flag(56), apart: flag(60),
      location: flag(52) ? Object.freeze({ file, line: Number(this.view.getBigInt64(at + 40, true)) }) : undefined,
    };
  }
}

/** An entity's number where a constructor takes a name: the object of an entity the store has. */
class Held {
  constructor(id) {
    this.id = id;
  }
}

const KINDS = new Map();  // a kind's class -> its number, its .dd name and its members, its parent's with them
const DOMAINS = new Map();  // a store's class -> its C prefix and its kinds' classes, each at its number less one
const same = (value) => value;

let layerOf, entityAt, keep;  // a store's own, for this module alone
let idIn, storeOf;  // an entity's

/** The kind's number of a class; 0, any kind, for Entity itself. */
const kindOf = (type) => {
  if (type === Entity) return 0;
  const kind = KINDS.get(type);
  if (!kind) throw new TypeError(`${type?.name ?? type} is no kind of a domain`);
  return kind.number;
};

/** A domain's store: its entities and their checks. */
export class Store {
  #layer;
  #entities = new Map();  // the object given for each entity, so there is one

  static {
    layerOf = (store) => store.#layer;
    entityAt = (store, id) => {
      const had = store.#entities.get(id);
      if (had) return had;
      const kind = store.#layer.number("kind_of", id);
      const Type = kind ? DOMAINS.get(store.constructor).kinds[kind - 1] : Entity;
      const made = new Type(store, new Held(id));
      store.#entities.set(id, made);
      return made;
    };
    keep = (store, id, entity) => store.#entities.set(id, entity);
  }

  constructor(layer) {
    if (!(layer instanceof Layer)) throw new TypeError(`${new.target.name} is opened with ${new.target.name}.open`);
    this.#layer = layer;
  }

  static async open(source) {
    return new this(await Layer.open(source, DOMAINS.get(this).prefix));
  }

  load(document) {
    this.#layer.withText(typeof document === "string" ? document : JSON.stringify(document) ?? "", (at, size) => this.#layer.do("load", at, size));
  }
  find(type, name) {
    const id = this.#layer.named("find", kindOf(type), name);
    return id ? entityAt(this, id) : undefined;
  }
  all(type = Entity) {
    return this.#walk(kindOf(type));
  }
  *#walk(kind) {
    for (let id = 0; (id = this.#layer.number("next", kind, id)); ) yield entityAt(this, id);
  }
  has(entity) {
    return storeOf(entity) === this && this.#layer.holds(idIn(entity));
  }
  delete(entity) {
    const id = idOf(this, entity);
    this.#layer.do("delete", id);
    this.#entities.delete(id);
  }
  check() {
    const findings = [];
    for (let i = 0, count = this.#layer.number("check"); i < count; ++i) {
      const finding = this.#layer.finding(i);
      finding.entity = finding.entity ? entityAt(this, finding.entity) : undefined;
      findings.push(Object.freeze(finding));
    }
    return findings;
  }
  report() {
    return this.#layer.text("findings_json");
  }
}

/** An entity's number in the store; an object that is no entity of it is refused. */
const idOf = (store, entity) => {
  if (!(entity instanceof Entity)) throw new Refusal("argument", "an entity was expected");
  if (storeOf(entity) !== store) throw new Refusal("argument", `${entity} is of another store`);
  return idIn(entity);
};

/** An entity: a reference to its value in the store. */
export class Entity {
  #store;
  #id;

  static {
    idIn = (entity) => entity.#id;
    storeOf = (entity) => entity.#store;
  }

  constructor(store, name, fields = {}) {
    this.#store = store;
    if (name instanceof Held) this.#id = name.id;
    else this.#create(store, name, fields, kindOf(new.target));
    Object.preventExtensions(this);  // a property the kind has not is refused, not kept beside the store
  }

  #create(store, name, fields, kind) {
    if (!(store instanceof Store) || !DOMAINS.get(store.constructor).kinds.includes(this.constructor)) throw new TypeError(`${this.constructor.name} is of another domain than its store`);
    this.#id = layerOf(store).named("create", kind, name);
    keep(store, this.#id, this);
    try {
      for (const [field, value] of Object.entries(fields)) {
        if (!KINDS.get(this.constructor).members.has(field)) throw new TypeError(`${this.kind} has no ${field}`);
        this[field] = value;
      }
    } catch (refused) {
      store.delete(this);
      throw refused;
    }
  }

  get store() {
    return this.#store;
  }
  get name() {
    return layerOf(this.#store).text("name_of", this.#id);
  }
  get kind() {
    return KINDS.get(this.constructor)?.name;
  }
  toString() {
    return `${this.kind ?? "an entity of an unknown kind"} ${this.#store.has(this) ? this.name : "(deleted)"}`;
  }
}

/** What a ref names: read and written in the store. */
export class Refs {
  #entity;
  #ref;

  constructor(entity, ref) {
    this.#entity = entity;
    this.#ref = ref;
  }

  static of(entity, ref) {
    const store = storeOf(entity);
    return layerOf(store).entities("targets", idIn(entity), ref).map((id) => entityAt(store, id));
  }
  /** The ref names these alone; when one is refused, what it named. All are added before any is taken out. */
  static replace(entity, ref, targets) {
    const refs = new Refs(entity, ref), had = new Set(Refs.of(entity, ref)), added = [];
    try {
      for (const target of targets) {
        refs.add(target);
        added.push(target);
      }
    } catch (refused) {
      for (const target of added) if (!had.has(target)) refs.delete(target);
      throw refused;
    }
    refs.clear();
    for (const target of added) refs.add(target);
  }

  #change(name, target) {
    const store = storeOf(this.#entity), layer = layerOf(store), id = idIn(this.#entity);
    if (typeof target === "string") layer.withName(target, (at, size) => layer.do(`${name}_name`, id, this.#ref, at, size));
    else layer.do(name, id, this.#ref, idOf(store, target));
  }
  add(target) {
    this.#change("add", target);
    return this;
  }
  delete(target) {
    this.#change("remove", target);
  }
  clear() {
    layerOf(storeOf(this.#entity)).do("clear", idIn(this.#entity), this.#ref);
  }
  has(entity) {
    return Refs.of(this.#entity, this.#ref).includes(entity);
  }
  get size() {
    return Refs.of(this.#entity, this.#ref).length;
  }
  [Symbol.iterator]() {
    return Refs.of(this.#entity, this.#ref)[Symbol.iterator]();
  }
}

// ---- how a value crosses: JSON, each type giving what JavaScript has for it and taking it back ----------------------
/** A text, a date, a duration, an enum's value, a float, a quantity or a bool: as JSON has it. */
export const plain = { give: same, take: same };
/** An int, exact or refused. */
const exact = (value) => {
  if (Number.isInteger(value) && !Number.isSafeInteger(value)) throw new Refusal("type", `${value} is past the ints a number holds exactly`);
  return value;
};
export const int = { give: exact, take: exact };
// what is no collection crosses as it is, for the store to refuse
const members = (of) => (value) => (value !== null && typeof value === "object" && Symbol.iterator in value ? Array.from(value, of.take) : value);
export const list = (of) => ({ give: (value) => Object.freeze(value.map(of.give)), take: members(of) });
export const set = (of) => ({ give: (value) => new Set(value.map(of.give)), take: members(of) });
export const map = (of) => {
  const each = (pairs, how) => Object.fromEntries(Array.from(pairs, ([key, value]) => [key, how(value)]));
  return {
    give: (value) => Object.freeze(each(Object.entries(value), of.give)),
    take(value) {
      if (value === null || typeof value !== "object") return value;
      if (Symbol.iterator in value && !(value instanceof Map)) return Array.from(value);  // a list or a set, for the store to refuse
      return each(value instanceof Map ? value : Object.entries(value), of.take);
    },
  };
};

// ---- a kind's members ------------------------------------------------------------------------------------------------
export const field = (number, type) => ({
  get() {
    const json = layerOf(storeOf(this)).textIfAny("get_json", idIn(this), number);
    return json === undefined ? undefined : type.give(JSON.parse(json));
  },
  set(value) {
    const layer = layerOf(storeOf(this)), id = idIn(this);
    if (value === undefined) layer.do("unset", id, number);
    // what JSON has no text for is written as null, which no field takes
    else layer.withText(JSON.stringify(type.take(value)) ?? "null", (at, size) => layer.do("set_json", id, number, at, size));
  },
});
export const one = (number) => ({
  get() {
    return Refs.of(this, number)[0];
  },
  set(target) {
    Refs.replace(this, number, target === undefined ? [] : [target]);
  },
});
export const many = (number) => ({
  get() {
    return new Refs(this, number);
  },
  set(targets) {
    const all = targets === undefined ? [] : [...targets], store = storeOf(this);
    for (const target of all) idOf(store, target);  // a name is added alone: one written before cannot be told from a new one
    Refs.replace(this, number, all);
  },
});
export const inverse = (number) => ({
  get() {
    const store = storeOf(this);
    return Object.freeze(layerOf(store).entities("sources", idIn(this), number).map((id) => entityAt(store, id)));
  },
});

/** A kind's class: its number in the C layer, its .dd name, its own members. */
export const define = (type, number, name, own) => {
  KINDS.set(type, { number, name, members: new Set([...(KINDS.get(Object.getPrototypeOf(type))?.members ?? []), ...Object.keys(own)]) });
  for (const [member, access] of Object.entries(own)) Object.defineProperty(type.prototype, member, { ...access, enumerable: true, configurable: true });
};
/** A store's class: its C prefix and its kinds' classes in the order of their numbers. */
export const lists = (type, prefix, kinds) => {
  DOMAINS.set(type, { prefix, kinds });
};
