// The types of dd_face.js: what the TypeScript face of every domain shares (DS-1367).

/** Why the store refused a call: the C layer's statuses. */
export type Status =
  | "argument" | "gone" | "member" | "type" | "absent" | "exists" | "abstract" | "ambiguous" | "document" | "memory" | "internal";

/** A call the store refused, which changed nothing. */
export declare class Refusal extends Error {
  constructor(status: Status, message: string);
  readonly status: Status;
}

/** A domain's module: compiled, its bytes, or the response that brings them (`fetch("shop.wasm")`). */
export type Source = WebAssembly.Module | ArrayBuffer | ArrayBufferView<ArrayBuffer> | {
  readonly ok: boolean;
  readonly status: number;
  readonly statusText: string;
  readonly url: string;
  arrayBuffer(): Promise<ArrayBuffer>;
};

/** A kind's class, abstract or not. */
export type Kind<T extends Entity> = abstract new (...given: never[]) => T;
export type Items<T> = Iterable<T>;
export type Values<T> = ReadonlySet<T>;

/** An entity: a reference to its value in the store, the same object each time. One the store has deleted is refused.
 *  What is not its domain's opens with a $: an attribute may be called name, kind or store. */
export declare class Entity {
  protected constructor(store: Store, name: string);
  get $store(): Store;
  /** Its name, without its domain. */
  get $name(): string;
  /** Its kind as the domain names it, `domain:kind`; undefined for a loaded instance of a kind it does not declare. */
  get $kind(): string | undefined;
  toString(): string;
}

/** The entities a ref to many names, in the order written: read and changed in the store. */
export declare class Refs<T extends Entity> implements Iterable<T> {
  private constructor();
  /** Names the target too: an entity, or a name, which may be of none yet. Nothing when it did. */
  add(target: T | string): this;
  /** Names it no more. Nothing when it did not. */
  delete(target: T | string): void;
  clear(): void;
  has(entity: Entity): boolean;
  get size(): number;
  [Symbol.iterator](): ArrayIterator<T>;
}

/** What a check found. */
export interface Finding {
  readonly code: string;
  readonly severity: string;
  readonly message: string;
  /** The name of the entity it is about, `domain:name`; empty when it is about none. */
  readonly subject: string;
  readonly entity: Entity | undefined;
  /** Where the entity is written, for one a document placed. */
  readonly location: { readonly file: string; readonly line: number } | undefined;
  /** Its severity fails the check, as the domain declares. */
  readonly fails: boolean;
  /** Its severity is kept apart: dd check lists it under coverage. */
  readonly apart: boolean;
}

/** A domain's store: its entities and their checks. It and all it holds go with the object: there is nothing to close. */
export declare class Store {
  protected constructor();
  /** A new store, empty. Compile the module once (`WebAssembly.compile`) to open many. */
  static open<S extends Store>(this: { readonly prototype: S }, source: Source | Promise<Source>): Promise<S>;
  /** Adds every instance of a dd-ir/0 document, its text or its object; all of them, or none when it is refused. */
  load(document: string | object): void;
  /** The entity of the kind, or of one derived from it, with that name, bare or `domain:name`. */
  find<T extends Entity>(kind: Kind<T>, name: string): T | undefined;
  /** The entities of the kind and of those derived from it, or every one, in the order they were made. */
  all(): IterableIterator<Entity>;
  all<T extends Entity>(kind: Kind<T>): IterableIterator<T>;
  has(entity: Entity): boolean;
  /** Deletes the entity. A ref that named it keeps the name, which now names nothing: check says so. */
  delete(entity: Entity): void;
  /** What the domain's checks find in the store as it stands, in dd check's order: an array that stays as it is, whatever is written after. */
  check(): readonly Finding[];
  /** The findings of what the store holds now as the document dd check writes, byte for byte: checked first when nobody has, or something was written since. */
  report(): string;
}
