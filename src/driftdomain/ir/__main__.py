"""python -m driftdomain.ir <ir.json> --out <dir>: a domain's C++, its store and checks."""
from driftdomain.ir.generator import Generator

raise SystemExit(Generator.main())
