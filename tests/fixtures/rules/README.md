# The rule language's fixtures (DS-960)

Exported by ds 0.3.130 (driftspec v0.3.130, 4d0beeb8), the repository's DS_VERSION, from `tests/fixtures/rules/designs`:
for each case, `python3 tools/rule_fixtures.py case <ds> <dd read <driftspec>/domains/driftspec> tests/fixtures/rules/designs/<case>
tests/fixtures/rules/cases/<case>` writes its `instances.json` and `findings.json`. Re-export every case when DS_VERSION
moves; `test_one_ds_version` holds this line to it.
