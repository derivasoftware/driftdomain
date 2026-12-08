# ds's grammar corpus, the files that write rules and definitions

Copied from driftspec `grammar/test/corpus/` at origin/main 3f86acc7 (ds 0.3.26): `logic.txt`, `details.txt`.
`test_rules_corpus` reads every rule and definition clause in their sources with the runtime's rule parser
(`drift::dd::store::rules::Parser`) and holds what it reads to the tree tree-sitter writes for it here, so the hand
parser and ds's grammar cannot drift silently. `tools/rule_fixtures.py corpus --check <driftspec checkout>` says whether these
copies still are ds's; `corpus --sync` refreshes them.
