// The .dd grammar (dd PoC, SYNTAX): a domain written as data (enums, traits, entities with attributes and refs,
// checks, words; an entity's drawn block, DS-1353), layers that join domains, and instances in the generic block syntax.
// Source of truth: example.ideas.dd (v2). Line breaks are whitespace: every construct starts with its keyword, and
// a `key:` (a name with its colon, no space between) starts an entry, so nothing depends on where a line ends.

const NAME = /[A-Za-z_][A-Za-z0-9_]*(-[A-Za-z0-9_]+)*/;
// a ds identity's tail after its first name (DS-957): its packages after @, then its modules and names after ::, as ds
// writes it (driftcore@drift@core::finding::Location); at least one @ or ::, so a plain name stays a name
const PATH_TAIL = choice(seq(repeat1(seq('@', NAME)), repeat(seq('::', NAME))), repeat1(seq('::', NAME)));

module.exports = grammar({
  name: 'dd',
  extras: $ => [/\s/, $.comment],
  word: $ => $.name,

  // `rule name : severity` is a named rule when a body follows, else an expression that is a name: decided at `{`
  conflicts: $ => [[$.rule, $._primary], [$._primary, $.first], [$._primary, $.count]],

  rules: {
    source_file: $ => repeat(choice($.trait, $.domain, $.layer, $.instance, $.style)),

    // the presentation layer's rules of a domain's scene (DS-1336): read whole by driftcore, which is the one that reads
    // the rule language; the grammar takes the block as one piece of text up to its closing brace
    style: $ => seq('style', field('body', $.style_body)),
    style_body: _ => token(seq('{', /[^}]*/, '}')),

    comment: _ => token(seq('//', /[^\n]*/)),

    // ---- names -------------------------------------------------------------------------------------------------
    name: _ => NAME,
    // a name of another domain, written with its domain and no space: parcels:requirement
    // another domain's name, through its modules: driftspec:structure.class
    qualified_name: _ => token(seq(NAME, ':', NAME, repeat(seq('.', NAME)))),
    // a name through modules of this domain, searched from the current module outwards: structure.class
    dotted_name: _ => token(seq(NAME, repeat1(seq('.', NAME)))),
    _type_name: $ => choice($.qualified_name, $.dotted_name, $.name),
    // an instance named by its path, as ds names an entity (DS-957): two Locations in two modules are two instances
    path: _ => token(seq(NAME, PATH_TAIL)),
    // a path in another domain, written with its domain and no space: driftspec:driftcore@drift@core::finding::Location
    qualified_path: _ => token(seq(NAME, ':', NAME, PATH_TAIL)),
    // an id of another spec, its domain always first (DS-957, the Owner): driftspec:alpha:REQ-00001-1; a bare
    // alpha:REQ-00001-1 is a name of the domain alpha, whatever is loaded
    spec_name: _ => token(seq(NAME, ':', NAME, ':', NAME, optional(PATH_TAIL))),
    // a name and its colon, written together: the start of an entry (words, an instance field, a drawn block's)
    key: _ => token(seq(NAME, ':')),

    string: _ => token(seq('"', repeat(choice(/[^"\\\n]/, /\\./)), '"')),
    number: _ => /\d+(\.\d+)?/,
    boolean: _ => choice('true', 'false'),

    // ---- trait ---------------------------------------------------------------------------------------------------
    trait: $ => seq('trait', field('name', $.name), '{', repeat($._trait_item), '}'),
    _trait_item: $ => choice($.enum, $.attribute, $.ref, $.transitions, $.rule),

    // ---- domain --------------------------------------------------------------------------------------------------
    domain: $ => seq('domain', field('name', $.name), '{', repeat($._domain_item), '}'),
    _domain_item: $ => choice($.module, $.enum, $.trait, $.entity, $.check, $.diagnostic, $.domain_rule, $.definition, $.words,
      $.relation, $.type_alias, $.tag, $.code, $.order, $.severity_row, $.rename, $.predicate),
    // PROVISIONAL: a free check of the core under the domain's own code and severity
    rename: $ => seq('rename', field('core', $.name), 'as', field('code', $.name), ':', field('severity', $.name)),
    // PROVISIONAL: a named predicate over typed parameters, callable in checks, may call itself (recursion)
    predicate: $ => seq('predicate', field('name', $.name), '(', $.binding, repeat(seq(',', $.binding)), ')', ':',
      field('expression', $._expression)),
    // PROVISIONAL: the order the domain's entities are listed in (the tables', the manual's), whatever the files'
    order: $ => seq('order', '{', optional(seq($._type_name, repeat(seq(',', $._type_name)), optional(','))), '}'),
    // PROVISIONAL: a severity's row: whether a finding of it fails the check, is kept apart, and the editor's word
    severity_row: $ => seq('severity', field('name', $.name), repeat(field('flag', choice('fails', 'kept-apart'))),
      'editor', field('editor', $.name)),
    // a module groups a domain's items; it nests, and a module reopened (in the same or another file) is one
    module: $ => seq('module', field('name', $.name), '{', repeat($._domain_item), '}'),

    // a semantic group of the domain's entities, declared once with its meaning (DS-1376): groups overlap, where a module is
    // a namespace; an entity says which it is in with `tags`
    tag: $ => seq('tag', field('name', $.name), field('meaning', $.doc)),

    // PROVISIONAL: `enum status : status { ... }` gives the enum a field type family (a domain `type`)
    enum: $ => seq('enum', field('name', $.name), optional(seq(':', field('family', $._type_name))), '{', optional(seq($.name, repeat(seq(',', $.name)), optional(','))), '}'),

    // `concept`: a main concept of the domain, a word of the company's dictionary; an entity without it is a utility. Nothing
    // inherits it (DS-1376)
    // PROVISIONAL (SYNTAX-PENDING.md): `abstract` (no instance is of it, only of a kind derived from it, DS-974), `top`
    // (it may stand outside any package) and a meaning string after the header
    entity: $ => seq('entity', field('name', $.name), optional(seq(':', field('base', $._type_name))),
      optional(field('concept', 'concept')), optional(field('abstract', 'abstract')), optional(field('top', 'top')), optional(field('meaning', $.doc)), '{', repeat($._entity_item), '}'),
    // a meaning: one string, or several written one after the other (joined), as a long C++ string is
    doc: $ => repeat1($.string),
    _entity_item: $ => choice($.uses_trait, $.tagged, $.name_rule, $.revision_rule, $.attribute, $.ref, $.drawn),
    // DS-1353: how the entity's instances are drawn in its tool, by default: fields as an instance writes them, keyed by
    // the properties of driftcore's rule language (letter: R, chip: REQ, accent: hue-7, accent: "#c0392b")
    drawn: $ => seq('drawn', '{', repeat($.field), '}'),
    uses_trait: $ => seq('trait', field('trait', $._type_name)),
    // tags design, artefacts: the semantic groups the entity is in, each a `tag` of its domain (DS-1376)
    tagged: $ => seq('tags', field('tag', $.name), repeat(seq(',', field('tag', $.name)))),
    name_rule: $ => seq('name', 'matches', field('pattern', $.string)),
    // DS-961: the suffix of an instance's name that is its revision (REQ-00012-2: "-\d+$"); the rest is its base
    revision_rule: $ => seq('revision', field('pattern', $.string)),

    // PROVISIONAL: who sets it (`syntax`, `derived`; written when neither), `identity`, `held` (an instance that writes
    // none holds its container's, up the containment tree, DS-962), and its meaning. `syntax(<clause>)`: the text is the rule
    // language's, read as that clause of a rule or a definition (for, where, holds, never, if; a definition's parameters; DS-960)
    attribute: $ => seq('attribute', field('name', $.name), ':', field('type', $.type),
      optional(seq('=', field('default', choice($._literal, $.list, $.map)))),
      repeat(choice(field('modifier', choice('derived', 'identity', 'held')),
        seq(field('modifier', 'syntax'), optional(seq('(', field('clause', $.name), ')'))))),
      optional(field('meaning', $.doc)),
      optional($.rule_block)),
    type: $ => seq(field('name', $._type_name), optional(seq('<', $.type, repeat(seq(',', $.type)), '>')),
      optional(field('optional', '?'))),

    // PROVISIONAL: a target may be a union (a | b) or any kind (*); a meaning after it. `ordered` after a contains
    // base: what it holds is known by its place, not its name (DS-1044). `derived` after the base, or with none: the
    // relation is derived from others, not written (the Owner, 2026-12-11, decision 3; DS-1084)
    ref: $ => seq('ref', field('name', $.name), '->', field('target', $._target), field('multiplicity', $.multiplicity),
      optional(seq(':', field('base', $.name), optional(field('ordered', 'ordered')))),
      optional(field('derived', 'derived')),
      optional(seq('inverse', field('inverse', $.name))),
      optional(field('meaning', $.doc)), optional($.rule_block)),
    _target: $ => choice($._type_name, $.union, $.any_kind),
    union: $ => seq($._type_name, repeat1(seq('|', $._type_name))),
    any_kind: _ => '*',
    multiplicity: $ => seq('[', field('min', $.number), optional(seq('..', field('max', choice($.number, '*')))), ']'),

    rule_block: $ => seq('{', repeat($.rule), '}'),

    // rule <expression> [: severity]: an unnamed rule. rule <name> : <severity> { <body> [message "…"] }: a named
    // one, whose body is an expression or `when … then …` (read as when implies then)
    rule: $ => choice(
      seq('rule', field('expression', $._expression), optional(seq(':', field('severity', $.name)))),
      seq('rule', field('name', $.name), ':', field('severity', $.name), '{',
        choice(seq('when', field('when', $._expression), 'then', field('then', $._expression)), field('expression', $._expression)),
        optional(seq('message', field('message', $.string))), '}')),

    // the allowed transitions of an enum-valued attribute: chains of states, each ->-joined
    transitions: $ => seq('transitions', field('attribute', $.name), '{', repeat($.chain), '}'),
    chain: $ => seq($.name, repeat1(seq('->', $.name))),

    check: $ => seq('check', field('code', $.name), ':', field('severity', $.name), $._case),
    // a finding the domain's data may have (DS-1379): its code, severity, meaning, fix and note, once, and a case of it in
    // braces; with neither severity nor texts, one more case of a code declared elsewhere in the domain
    diagnostic: $ => seq('diagnostic', field('code', $.name), choice(
      seq(':', field('severity', $.name), optional(field('meaning', $.doc)), optional(seq('fix', field('fix', $.doc))),
        optional(seq('note', field('note', $.doc))), optional($._finding_case)),
      $._finding_case)),
    // the logic of a diagnostic's case: a rule's, over the domain's instances, then how its finding is told
    _finding_case: $ => seq('{', optional(seq('for', $._binding, repeat(seq(',', $._binding)))),
      repeat(choice($.rule_where, $.rule_holds, $.rule_never, $._told)), '}'),
    // a rule of the domain's own design (DS-1379), written as DriftSpec writes a rule: what it speaks about (for), which of
    // them (where) and what holds of each or must never happen, literals joined by commas over the metadomain's kinds and
    // relations. A name of the domain stands for what it names, any other bare name is a variable
    domain_rule: $ => seq('rule', field('name', $.name), '{',
      repeat(choice($.rule_text, $.rule_severity, $.rule_for, $.rule_where, $.rule_holds, $.rule_never)), '}'),
    // a relation derived from others, by its parameters: each `if` line is one way it holds, as DriftSpec's (DS-1379)
    definition: $ => seq('definition', field('name', $.name), '(', field('parameter', $.name), repeat(seq(',', field('parameter', $.name))), ')',
      '{', repeat(choice($.rule_text, $.definition_case)), '}'),
    definition_case: $ => seq('if', $._literals),
    rule_text: $ => seq(field('key', alias(token(prec(1, choice('title:', 'rationale:', 'note:'))), $.key)), field('text', $.line_text)),
    line_text: _ => token(prec(-1, /[^\s][^\n]*/)),
    rule_severity: $ => seq(token(prec(1, 'severity:')), field('severity', choice('error', 'warning'))),
    rule_for: $ => seq('for', $.range, repeat(seq(',', $.range))),
    range: $ => seq(field('kind', $.name), repeat(seq('|', field('kind', $.name))), field('variable', $.name),
      optional(seq('in', field('scope', $._type_name)))),
    rule_where: $ => seq('where', $._literals),
    rule_holds: $ => seq('holds', $._literals),
    rule_never: $ => seq('never', $._literals),
    _literals: $ => seq($.rule_literal, repeat(seq(',', $.rule_literal))),
    rule_literal: $ => seq(optional(field('negated', 'not')), choice($.relation_atom, $.kind_atom, $.in_atom, $.compare_atom, $.call)),
    relation_atom: $ => seq(field('left', $._type_name), field('relation', $.name), field('right', $._type_name)),
    kind_atom: $ => seq(field('left', $._type_name), 'is', field('kind', $.name)),
    in_atom: $ => seq(field('left', $._term), 'in', field('right', $._term)),
    compare_atom: $ => seq(field('left', $._term), field('operator', choice('=', '!=', '<', '<=', '>', '>=', 'matches')), field('right', $._term)),
    // a value, a name or what a function makes of them (count, written, unknown...), which only a diagnostic may call (DS-1379)
    _term: $ => choice($.property_term, $._type_name, $.boolean, $.number, $.string, $.list, $.call, $.count, $.first),
    property_term: $ => seq(field('property', choice('name', 'id', 'kind')), '(', field('of', $.name), ')'),
    // the logic of a check
    _case: $ => seq('{',
      // no `for`: one evaluation over the workspace, a finding with no subject
      optional(seq('for', $._binding, repeat(seq(',', $._binding)))),
      // the clauses after for, as one repeat of alternatives: CheckReader holds them to this order, each once (where,
      // never/always, values, report at, place at, binds, message, fix), so the texts read are a seq of optionals' alone; a
      // seq of optionals copies each expression's states per set of clauses that may follow it (DS-1054)
      repeat(choice(
        seq('where', field('where', $._expression)),
        // no never/always: every binding that passes `where` is a finding
        seq(field('quantifier', choice('never', 'always')), field('condition', $._expression)),
        $._told,
        seq('fix', field('fix', $.string)))), '}'),
    // how a finding is told: its values, its subject, its place, what it binds and what it says
    _told: $ => choice(
        // values { fields: changed-keys(a.hashes, b.hashes, ["status"]) }: names the message reads as {fields}
        seq('values', '{', repeat($.value_entry), '}'),
        // PROVISIONAL: `report at E`: the finding's subject (an entity), or a ref (its owner, at the ref's written place)
        seq('report', 'at', field('subject', $._expression)),
        // PROVISIONAL: `place at P`: where the finding is written, apart from its subject: an entity's line, or
        // closing(c), where the ref that closes a cycle is written; none, absent or unwritten: the subject's (DS-1048)
        seq('place', 'at', field('place', $._primary)),
        // `binds E, ...`: the entities the finding binds besides its subject, each a variable the check binds (DS-1126)
        seq('binds', field('binds', $.name), repeat(seq(',', field('binds', $.name)))),
        seq('message', field('message', $.string))),
    _binding: $ => choice($.binding, $.element_binding, $.cycle_binding, $.group_binding),
    // PROVISIONAL: `group g of class c by c.name`: each group of instances with the same key, in instance order
    group_binding: $ => seq('group', field('variable', $.name), 'of', field('kind', $._type_name), field('member', $.name),
      'by', field('key', $._expression)),
    // PROVISIONAL: `cycle c in inherits of class`: each cycle of a ref over a kind, once, as its closed path [A, B, A]
    cycle_binding: $ => seq('cycle', field('variable', $.name), 'in', field('ref', $.name), 'of', field('kind', $._type_name)),
    value_entry: $ => seq(field('key', $.key), field('value', $._expression), optional(',')),
    binding: $ => seq(field('kind', $._type_name), field('variable', $.name)),
    // `t in r.tags`: one binding per member of a collection, or per target a ref writes (resolved or open)
    element_binding: $ => seq(field('variable', $.name), 'in', field('collection', $._expression)),

    words: $ => seq('words', '{', repeat($.word_entry), '}'),
    // entries one per line or on one line, a comma between them optional (example.dd writes them so)
    word_entry: $ => seq(field('key', $.key), field('text', $.string), optional(',')),

    // ---- layer: relations between domains loaded together ------------------------------------------------------------
    layer: $ => seq('layer', field('name', $.name), 'uses', $.name, repeat(seq(',', $.name)), '{', repeat(choice($.relation, $.extension)), '}'),
    // DS-1004: an entity of a domain the layer uses, given attributes from outside; the domain is not edited
    extension: $ => seq('extend', field('entity', $._type_name), '{', repeat($.attribute), '}'),
    // a relation of a layer, or (PROVISIONAL) of a domain: a relation kind with its meaning and the kinds it joins
    relation: $ => seq('relation', field('name', $.name), optional(seq(':', field('base', $.name))),
      optional(field('meaning', $.doc)), optional(seq('{', $.relation_end, $.relation_end, '}'))),
    relation_end: $ => seq(field('side', choice('from', 'to')), field('kind', $._target),
      optional(field('cardinality', choice('one', 'many')))),
    // PROVISIONAL: a field type family of the domain, read as its base (name, names, params... are text)
    type_alias: $ => seq('type', field('name', $.name), ':', field('base', $.type)),
    // PROVISIONAL: a code of the catalogue, in order, with its severity, meaning and fix, and a note on the code itself
    // (DS-1183: what ds's Code enum says of it)
    code: $ => seq('code', field('code', $.name), ':', field('severity', $.name), optional(field('meaning', $.doc)),
      optional(seq('fix', field('fix', $.doc))), optional(seq('note', field('note', $.doc)))),

    // ---- instances: the generic block syntax, no grammar of their own ----------------------------------------------
    instance: $ => seq(field('kind', $._type_name), field('name', choice($.name, $.path, $.qualified_name, $.spec_name)), '{', repeat(choice($.field, $.link)), '}'),
    field: $ => seq(field('key', $.key), field('value', $._value)),
    // @ref target [target ...]: one link names one or several targets
    link: $ => seq('@', field('relation', $.name), repeat1(field('target', choice($._type_name, $.path, $.qualified_path, $.spec_name)))),
    _value: $ => choice($._literal, $.list),
    list: $ => seq('[', optional(seq($._literal, repeat(seq(',', $._literal)), optional(','))), ']'),
    // a map default: {} or { key: literal, ... }
    map: $ => seq('{', repeat(seq(field('key', $.key), field('value', $._literal), optional(','))), '}'),
    _literal: $ => choice($.string, $.number, $.boolean, $.name),

    // ---- expressions: rules and checks ---------------------------------------------------------------------------
    _expression: $ => choice($.implies, $.or, $.and, $.not, $.comparison, $._primary),
    implies: $ => prec.right(1, seq(field('left', $._expression), 'implies', field('right', $._expression))),
    or: $ => prec.left(2, seq(field('left', $._expression), 'or', field('right', $._expression))),
    and: $ => prec.left(3, seq(field('left', $._expression), 'and', field('right', $._expression))),
    not: $ => prec(4, seq('not', field('operand', $._expression))),
    comparison: $ => prec.left(5, seq(field('left', $._expression),
      field('operator', choice('==', '!=', '>=', '<=', '>', '<', 'matches', 'in')), field('right', $._expression))),
    _primary: $ => choice($.any, $.all, $.first, $.count, $.call, $.member, $.list, $.string, $.number, $.boolean, $.name, $.parenthesized),
    call: $ => seq(field('function', $.name), '(', optional(seq($._expression, repeat(seq(',', $._expression)))), ')'),
    member: $ => prec.left(6, seq(field('object', choice($.name, $.member)), '.', field('member', $.name))),
    parenthesized: $ => seq('(', $._expression, ')'),
    // any(verification o where ...): some instance of the kind (its descendants too) passes the condition
    // PROVISIONAL (the `in` form): any(s in closure(u.specialised-by) where ...), some member of a collection
    // PROVISIONAL: all(...) beside any(...): every instance of the kind, or every member, passes where
    all: $ => seq('all', '(', choice(seq(field('kind', $._type_name), field('variable', $.name)),
                                     seq(field('variable', $.name), 'in', field('collection', $._expression))),
      optional(seq('where', field('where', $._expression))), ')'),
    // first(k in members(language) where ...): the first member of a collection that passes, absent when none (DS-973);
    // first(x) stays the call: the first of a group or a list
    // first(k in members(language) where ...): the first member of a collection that passes, absent when none (DS-973).
    // `first` is a keyword where the quantifier may stand, so first(x), the call, is read by this rule too, its
    // arguments as `argument`: the reader writes it as the call it always was
    first: $ => seq('first', '(', choice(
      seq(field('variable', $.name), 'in', field('collection', $._expression), 'where', field('where', $._expression)),
      seq(field('argument', $._expression), repeat(seq(',', field('argument', $._expression))))), ')'),
    // count(p in o.params where not written(p.default)): how many members of a collection pass (DS-1052).
    // `count` is a keyword where the quantifier may stand, as `first` is: count(x), the call, is read by this rule too,
    // its arguments as `argument`, and the reader writes it as the call it always was
    count: $ => seq('count', '(', choice(
      seq(field('variable', $.name), 'in', field('collection', $._expression), 'where', field('where', $._expression)),
      seq(field('argument', $._expression), repeat(seq(',', field('argument', $._expression))))), ')'),
    any: $ => seq('any', '(', choice(seq(field('kind', $._type_name), field('variable', $.name)),
                                     seq(field('variable', $.name), 'in', field('collection', $._expression))),
      optional(seq('where', field('where', $._expression))), ')'),
  },
});
