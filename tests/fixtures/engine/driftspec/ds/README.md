# The driftspec domain against ds (DS-1027)

`test_driftspec_as_ds` holds what `dd check` gives over `domains/driftspec` to what ds gives on one workspace. The test reads these files:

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
  --stem shop --written tests/fixtures/engine/driftspec/ds/shop.written.json --revision "driftspec <commit>"
```

`tests/integration/python/test_dsexport_records.py` replays the second step over the kept export. Then run `test_driftspec_as_ds`. A difference it reports is a change in ds: align the domain to it, or name it in the test if the domain's language cannot say it. The files here were recorded with ds 0.3.116 (driftspec 70b2d046), when DS-1109 added W-FIELD-VALUE's case at the end of `shop.ds`, a closed field of each kind written with a value it does not take and a deployment of each kind: the findings already recorded are unchanged, line for line, since 0.3.76 (DS-958's). Its export writes each parameter as a record, param_records, with its default (DS-1053).

## ds's marks: `metamodel.json` (DS-1093)

`test_ds_marks_parity` holds the driftspec domain's marks to ds's: the relations ds makes (`derived`) and the kinds that keep their children's order (`ordered`), as ds's export says them in its metamodel (DS-1094); and where each kind is held, the kinds ds gives as its `parents` (DS-984: a module's attributes, ds's REQ-00981-1). `metamodel.json` keeps only those, each relation and kind by name with its mark and its parents. It was recorded with ds 0.3.116 (driftspec 70b2d046, DS-1109), which adds the deployment, held by a package or a deployment and holding modules (ds's DS-950); to re-record it, from driftdomain's root:

```sh
(cd tests/fixtures/engine/driftspec/ds && <ds> export .) | python3 -c "import json,sys; d=json.load(sys.stdin); m=d['metamodel']; \
  json.dump({'ds': d['version'], 'relations': sorted(({'kind': r['kind'], 'derived': r['derived']} for r in m['relations']), key=lambda r: r['kind']), \
  'kinds': sorted(({'kind': k['kind'], 'ordered': k['ordered'], 'parents': sorted(k['parents'])} for k in m['kinds']), key=lambda k: k['kind'])}, sys.stdout, indent=2); print()" \
  > tests/fixtures/engine/driftspec/ds/metamodel.json
```

A difference the test reports is a mark ds and the domain no longer share: mark the domain's ref or contains ref as ds does.
