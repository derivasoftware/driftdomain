"""driftdomain: domains written as .dd, read by dd, generated as code a host compiles in.

`driftdomain.ir` writes a domain's C++ from the dd-ir/0 document `dd read` gives (`python -m driftdomain.ir`), and
`driftdomain.ir.dsgenerator` the same checks in ds's own shapes; `driftdomain.installed` says where the wheel put the
dd command, the domains and the mappings. The other modules here (`domain`, `cpp`, `binding`, `capi` and
`python -m driftdomain generate`) are October's spike: a Python face for a domain read from `ds export`, not from
.dd, untested and outside the design (DS-1180).
"""
__version__ = "0.0.1"
