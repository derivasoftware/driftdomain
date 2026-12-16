# The driftspec domain against ds (DS-1027)

`test_driftspec_as_ds` holds what `dd check` gives over `domains/driftspec` (driftspec's, at `driftspec.pin`, DS-1190) to what ds gives on one workspace. The test reads these files:

- **`shop.ds`**: one case of each of the domain's 17 codes, as ds writes it. This is the only file written by hand.
- **`shop.written.json`**: what ds's export leaves out, as the author wrote it: a box's language that ds's `Derivation::fillLanguages` rewrites to its first part (`langs`, `f`) before the export.
- **`shop.export.json`**: ds's export of the workspace, kept so the recording below can be replayed without ds.
- **`shop.instances.json`**: the workspace as dd reads it.
- **`shop.names.json`**: ds's ids as dd names them.
- **`shop.ds.json`**: what ds reported, its findings and coverage.

The last three are recorded from `shop.ds` with a ds build. To re-record them, for example after a ds release, run this from driftdomain's root:

```sh
(cd tests/fixtures/engine/driftspec/ds && <ds> export .) > tests/fixtures/engine/driftspec/ds/shop.export.json
PYTHONPATH=src python -m driftdomain.ir.dsexport tests/fixtures/engine/driftspec/ds/shop.export.json --out tests/fixtures/engine/driftspec/ds \
  --stem shop --written tests/fixtures/engine/driftspec/ds/shop.written.json --revision "driftspec <commit>" \
  --mapping <driftspec>/mappings/driftspec.json
```

`tests/integration/python/test_dsexport_records.py` replays the second step over the kept export. Then run `test_driftspec_as_ds`. A difference it reports is a change in ds: align the domain to it, or name it in the test if the domain's language cannot say it. The files here were recorded with ds 0.3.130 (driftspec v0.3.130, 4d0beeb8), the repository's DS_VERSION (`.gitlab-ci.yml`), which `test_one_ds_version` holds them to: re-record them when DS_VERSION moves. Against 0.3.121's recording, ds's findings are unchanged line for line; its export adds the derived `types` of every callable and sequence (DS-1176, DS-1178), which the double of ds's metamodel (`tests/support/dsdouble`) now declares as ds does.

## ds's marks: `metamodel.json` (DS-1093)

`test_ds_marks_parity` holds the driftspec domain's marks to ds's: the relations ds makes (`derived`) and the kinds that keep their children's order (`ordered`), as ds's export says them in its metamodel (DS-1094); and where each kind is held, the kinds ds gives as its `parents` (DS-984: a module's attributes, ds's REQ-00981-1). `metamodel.json` keeps only those, each relation and kind by name with its mark and its parents. It is recorded with the same ds, DS_VERSION; to re-record it, from driftdomain's root:

```sh
(cd tests/fixtures/engine/driftspec/ds && <ds> export .) | python3 -c "import json,sys; d=json.load(sys.stdin); m=d['metamodel']; \
  json.dump({'ds': d['version'], 'relations': sorted(({'kind': r['kind'], 'derived': r['derived']} for r in m['relations']), key=lambda r: r['kind']), \
  'kinds': sorted(({'kind': k['kind'], 'ordered': k['ordered'], 'parents': sorted(k['parents'])} for k in m['kinds']), key=lambda k: k['kind']), \
  'table': [{'kind': k['kind'], 'meaning': k['meaning'], 'top': k['top'], 'flags': k['flags'], 'parents': k['parents'], \
  'fields': [{'name': f['name'], 'type': f['type'], 'source': f['source'], 'meaning': f['meaning'], 'values': f['values']} for f in k['fields']]} \
  for k in m['kinds']]}, sys.stdout, indent=2); print()" \
  > tests/fixtures/engine/driftspec/ds/metamodel.json
```

Its `table` is ds's whole table of kinds in ds's order, each kind with its meaning, top, flags, parents and fields (DS-1189). `test_ds_kinds_link` holds the table `dsgenerator --only kinds` writes to it, so the driftspec domain and ds cannot drift apart unseen. ds appends a `note` to every kind that has none, so a generated kind without one matches a recorded kind whose last field is that note.

A difference the test reports is a mark ds and the domain no longer share: mark the domain's ref or contains ref as ds does.
