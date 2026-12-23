# Instances in .dd (DS-963)

`project/` and `broken/` are the PoC sketch's driftcore slice (`~/.local/share/flota/changes/dd-poc/driftspec-domain`,
2026-12-08) and `domain/` its driftspec domain, copied as they are but for its
themes, renamed in both and in the oracle (DS-1383). `project.instances.json` and
`broken.instances.json` are what the PoC's instance reader writes of them (driftdomain `spike/dd-poc-syntax`,
`syntax/reader/dd_read.py instances --domain driftspec --name <n> <n>/`): the oracle the C++ InstanceReader is held to,
byte for byte.
