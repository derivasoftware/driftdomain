# domain-driftspec: reader test data, a snapshot

`input/` is the driftspec domain as the PoC wrote it, `spike/dd-poc-domains` 8416ef40, copied here with the PoC's
examples when dd's reader was ported to C++ (f2d9a06, DS-598). `expected.ir.json` is what the PoC reader gave for it.
The reader tests hold `dd read` to that document byte for byte, so the snapshot holds still.

It is test data for the reader, not the domain. The driftspec domain is driftspec's own (DS-1190): `domains/driftspec`
and `mappings/driftspec.json` in the driftspec repository, which driftdomain's tests read at `driftspec.pin`.
