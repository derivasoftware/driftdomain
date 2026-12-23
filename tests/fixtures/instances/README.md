# Instances in .dd (DS-963)

`project/` and `broken/` are a slice of driftcore's design, and `domain/` a sketch of the driftspec domain, both from
the PoC and copied as they are but for its themes, renamed in both and in the oracle (DS-1383). `project.instances.json` and
`broken.instances.json` are what the PoC's instance reader writes of them (driftdomain `spike/dd-poc-syntax`,
`syntax/reader/dd_read.py instances --domain driftspec --name <n> <n>/`): the oracle the C++ InstanceReader is held to,
byte for byte.
