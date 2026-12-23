# Your domain in Python, on Windows

From a domain written in `.dd` to a wheel of your own: you build it, feed it from Python and ask what is wrong.

## 1. Install what it needs

- **Python 3.10 or later, 64-bit**, from python.org.
- **A C++ compiler**: [Build Tools for Visual Studio](https://visualstudio.microsoft.com/downloads/), with the workload
  "Desktop development with C++". Only the machine that builds a wheel needs it; the one that uses it does not.
- **driftdomain's wheel**, `driftdomain-<version>-py3-none-win_amd64.whl`, from this repository's
  [releases](https://github.com/derivasoftware/driftdomain/releases).

In PowerShell, in a folder for your project:

```powershell
py -m venv .venv
.venv\Scripts\python -m pip install cmake (Get-Item ~\Downloads\driftdomain-*-win_amd64.whl).FullName
```

To see it work first, the release also has the wheel of an example, a shop: `dd_shop-0.1.0-cp310-abi3-win_amd64.whl`.
Install it alike and go to step 4 with `import shop`.

## 2. Write the domain

`tasks.dd`:

```
domain tasks {
  severity error fails editor error
  severity warning editor warning

  enum state { open, done }

  entity person : static {
    attribute email: text?
  }

  entity task : static {
    attribute state: state = open
    attribute hours: int?
    ref owner -> person [0..1] : of  inverse tasks
    ref needs -> task [0..*] : depends  inverse needed-by
  }

  diagnostic E-TASK-DONE-EARLY : error "a task done before one it needs" {
    for task t
    where t.state = done
    never t needs n, n.state = open
    message "{t} is done and needs {n}, which is open"
  }

  diagnostic W-TASK-NO-OWNER : warning "a task nobody does" {
    for task t
    holds t owner p
    message "{t} has no owner"
  }
}
```

`.venv\Scripts\driftdomain read tasks.dd` prints the domain as dd reads it, or the line it cannot read;
`.venv\Scripts\driftdomain check tasks.dd` says what is wrong in it.

## 3. Build its wheel

`CMakeLists.txt`, beside it:

```cmake
cmake_minimum_required(VERSION 3.24)
project(tasks LANGUAGES CXX)
find_package(driftdomain REQUIRED)
driftdomain_generate(tasks DD "${CMAKE_CURRENT_SOURCE_DIR}/tasks.dd" PYTHON tasks)
driftdomain_wheel(tasks VERSION 0.1.0)
```

```powershell
$dd = .venv\Scripts\python -c "from driftdomain.installed import Installed; print(Installed().cmake().as_posix())"
.venv\Scripts\cmake -S . -B build "-Ddriftdomain_DIR=$dd" "-DPython3_EXECUTABLE=$PWD\.venv\Scripts\python.exe"
.venv\Scripts\cmake --build build --config Release --target tasks_wheel
.venv\Scripts\python -m pip install (Get-Item build\wheels\tasks-*.whl).FullName
```

`--config Release` is needed: without it Visual Studio builds for debugging, which asks for Python's debug libraries.
The wheel, in `build\wheels`, installs on any 64-bit Windows with Python 3.10 or later and needs nothing else there. To
build it again after a change with the same version, install it with `--force-reinstall`.

## 4. Feed it and check it

`try.py`:

```python
import tasks

store = tasks.Store()
ana = tasks.Person(store, "ana", email="ana@example.com")
design = tasks.Task(store, "design", hours=5, owner=ana)
build = tasks.Task(store, "build", state="done")
build.needs.add(design)

for f in store.check():
    print(f.severity, f.code, f.entity.name, "-", f.message)

design.state = tasks.State.done
build.owner = ana
print(len(store.check()), "findings; ana has", [t.name for t in ana.tasks])
```

```powershell
.venv\Scripts\python try.py
```

```
error E-TASK-DONE-EARLY build - build is done and needs design, which is open
warning W-TASK-NO-OWNER build - build has no owner
0 findings; ana has ['design', 'build']
```

- A value of another type is refused when it is written (`TypeError`); everything else is said by `check()`, when you ask.
- A finding has `code`, `severity`, `message` and `entity`, the object it is about.
- The list `check()` gives is of that moment: after a change, call it again.
- `store.load(text)` takes a whole document of instances instead.
- `store.findings_json()` gives the findings as JSON, always those of what the store holds now: it checks by itself when you
  have not, or when you changed something since.

More on the module: [Its Python module](../README.md#its-python-module-ds-1364).

## If something fails

| What it says | What to do |
|---|---|
| `No CMAKE_CXX_COMPILER could be found` | The C++ workload of the Build Tools is missing (step 1). |
| `has no headers (Python.h) of CPython 3.10 or later` | That Python has no development files: install python.org's. |
| `cannot open file 'python3_d.lib'` | `--config Release` is missing in the build. |
| `Could not find a package configuration file provided by "driftdomain"` | `$dd` is empty: is driftdomain installed in `.venv`? |
