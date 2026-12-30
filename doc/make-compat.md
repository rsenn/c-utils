# make syntax and conformance: Digital Mars, OrangeC and Pelles C

| Short | Program | Version | Install |
| --- | --- | --- | --- |
| DM | Digital Mars `MAKE.EXE` | 5.00 | `/opt/digitalmars-8.28/bin` |
| OM | OrangeC `omake.exe` | 6.0.20.1 | `/opt/orangecc-6.0/bin` |
| PO | Pelles C `pomake.exe` | 9.00.0 | `/opt/pellesc-9/bin` |

## 0. How this was established

- **[probe]** `tests/make-probe.py` runs small makefiles through all three under
  wine, with GNU make 4.2 as the reference. CRLF and LF makefiles gave the same
  results.
- **[code]** DM and PO were decompiled with Ghidra 12.2. All of DM's own code was
  read; of PO only the option, comment, directive and assignment parsing.
- **[src]** OM is open source (`LADSoft/OrangeC`, `src/omake`, tag `v6.0.21.1`,
  the closest to the installed 6.0.20.1).
- **[man]** The Digital Mars web manual and `help0009.chm` of Pelles C.

Statements without a tag are **[probe]**.

## 1. Summary

- **DM** is a small early-DOS-style make. It expands every macro when the line
  is read, has no conditionals and no `.PHONY`. It is far from POSIX.
- **OM** imitates GNU make (functions, pattern rules, `ifeq`) and is the closest
  to POSIX, but several features crash or misbehave.
- **PO** imitates Microsoft NMAKE (`!if`, inline files, `{dir}.c{dir}.obj:`). It
  has the basic POSIX rules and macros, and silently misreads GNU syntax.

## 2. POSIX features

| Feature | DM | OM | PO |
| --- | --- | --- | --- |
| target and prerequisite rules | yes | yes | yes |
| `target: ; command` | yes | yes | **no** |
| `.SUFFIXES` | **no** | yes | yes |
| `.x.y:` suffix rule | yes | yes | yes |
| `.x:` single-suffix rule | **no** | **crashes** | **no** |
| `=` expanded lazily | **no** | yes | yes |
| `:=` | **no** | yes | **no** |
| `::=` | **no** | **no** | **no** |
| `+=` adds a space | **no** `+=` | **no** | **no** |
| `?=` | **no** | yes | **no** |
| `!=` | **no** | **no** | **no** |
| `$(VAR:.c=.o)` | **no** | yes | yes |
| `VAR=value` on the command line | yes | **no** (`/DVAR=value`) | yes |
| environment as macros, file wins | yes | yes | yes |
| `$$` | yes | yes | yes |
| `$@`, `$?` | yes | yes, with `.\` | yes |
| `$<` | suffix rules | yes, with `.\` | suffix rules |
| `$(@D)`, `$(@F)` | **no** | **wrong** | `D` keeps the `\` or `/` |
| `include file` | yes | yes | **no** (`!include`) |
| `-include file` | **no** | yes | **no** |
| `-` and `@` prefixes | yes | yes | yes |
| `.DEFAULT` | yes | yes | yes |
| `.IGNORE`, `.SILENT` with a colon | **no** | yes | yes |
| `.PHONY` | **no** | **broken** | yes |
| failing command stops the build | not for shell commands | yes | yes |

| Option | DM | OM | PO |
| --- | --- | --- | --- |
| `-f file` | `-ffile` or `-f file` | `-ffile` only | `-f file` or `/F file` |
| several `-f` | last one wins | fails in the separate form | yes |
| `-e` | **no** | yes | yes |
| `-i`, `-s`, `-q`, `-t` | yes | yes | yes |
| `-k` | **no** | yes | yes |
| `-n` shows `@` lines | **no** | **no** | yes |
| `-p` | accepted, ignored **[code]** | yes | yes |
| `-r` | accepted, ignored **[code]** | yes | yes |
| `-S` | same as `-s` | accepted | same as `-s` |
| `-j` | **no** | **no** | **no** |
| exit status on error | 1, or the command's | 2 | 1 |
| exit status of `-q` | 1 | 1 | 255 |

## 3. Digital Mars make

### 3.1 Command line

    MAKE {target} {macro=text} {-dilnqst} [-fmakefile] {@file}

- `-d` explain, `-f` makefile (`-f-` is stdin), `-i` ignore errors, `-l` list
  expanded lines, `-n` no execution, `-q` question, `-s` silent, `-t` touch.
- `-p` and `-r` are accepted and do nothing. **[code]**
- `@file` or `@VAR` takes arguments from a file or environment variable.
- `MAKEFLAGS` is split at whitespace and read before the command line.
- The default makefile is `makefile`.

### 3.2 Lines

- `#` starts a comment anywhere, recipes included. `\#` and `!#` give a `#`.
  **[code]**
- A line ending in `\` **or `!`** continues. The manual names only `\`. So
  `@echo hi!` swallows the following line. **[code]**
- A last line without a newline is **dropped**, and so is a last line ending in
  `\` or `!`. **[code]**
- `include file` is the only directive. No quotes, no conditionals. **[code]**

### 3.3 Macros

- `NAME = text`. `$(NAME)`, `$X` and `$**`. No `${NAME}`, nesting, substitution
  references, functions or `+=`. **[code]**
- Every line, recipes included, is expanded **when it is read**. A macro has to
  be defined above its first use. **[code]**
- Lookup order: command line or makefile, environment, then **a file of that
  name**, whose first line becomes the value. Otherwise empty. The file step is
  not in the manual. **[code]**

### 3.4 Rules

- `targets : prerequisites [; command]`. `::` means the same as `:`. **[code]**
- A one-letter target needs a space before the colon (`a :`). `a:` is read as a
  drive letter.
- No wildcards, no pattern rules.
- Implicit rules are `.from.to :`, the first extension being the source. The
  manual writes `.targ_ext.dep_ext`, which reads the wrong way round.
  Extensions have at most 5 characters. Several pairs on one line share the
  commands. No `.SUFFIXES`: written with a colon it is an ordinary target.
  **[code]**
- Special targets: `.SILENT` and `.IGNORE` **without** a colon, `.DEFAULT:` with
  one. **[code]**
- A target with commands and no prerequisites always runs, even if the file
  exists.
- A prerequisite rebuilds only if it is strictly newer. **[code]**
- A missing target is not necessarily built: with `b : c`, neither existing, and
  commands for `c` that create no file, only the commands of `c` run. Recipes
  that create their targets behave as usual.

### 3.5 Recipes

- Any leading blank or tab makes a command line.
- Prefixes: `+` use the shell, `-` ignore errors, `@` no echo, `*` pass a long
  command line in `_CMDLINE`. The manual also lists `~`, which this binary does
  not handle. **[code]**
- The exit status of anything run **through the shell** (internal commands, `+`,
  `.bat`) is ignored. **[code]**
- `set` and `del` are done inside make. `set NAME` without `=` ends with
  `out of memory`.
- Automatic macros: `$@` target, `$?` newer prerequisites, `$**` all, `$*` name
  without extension, `$<` source of an implicit rule.

`*` works for any program: with more than 127 characters of arguments the
program gets `@_CMDLINE` (seen with `lib`). Without it the build stops with
`command line too long`. A line starting with `include` is an include
directive, even as the start of a target name such as `includes.obj:`.
**[tested]** See [old-windows-compilers.md](old-windows-compilers.md).

## 4. OrangeC omake

### 4.1 Command line

    omake [options] goals

`/B` rebuild all, `/C dir`, `/Dname=value`, `/Ipath`, `/K` keep response files,
`/R` no built-in variables, `/S` cancel `/k`, `/T` tree build, `/Wfile` what-if,
`/e`, `/ffile`, `/h`, `/i`, `/k`, `/n`, `/ogoal`, `/p`, `/q`, `/r`, `/s`, `/t`,
`/u`, `/w`. `-` works as well as `/`.

The shipped documentation is one paragraph saying it resembles GNU make.

### 4.2 What it has of GNU make

- `=`, `:=`, `?=`, `+=`, `define`/`endef`, `override`, `export`, `unexport`.
  **[src]**
- `ifeq`, `ifneq`, `ifdef`, `ifndef`, `else`, `endif`, `include`, `-include`,
  `vpath`. **[src]**
- Functions: `subst patsubst strip findstring filter filter-out sort word
  wordlist words firstword lastword dir notdir suffix basename addsuffix
  addprefix wildcard join realpath abspath if or and foreach call value eval
  origin flavor shell error warning info exists`. **[src]**
- Pattern rules, static suffix rules (`.SUFFIXES` starts as `.c .o .cpp .nas
  .asm`), second expansion, order-only prerequisites, target-specific
  variables. **[src]**
- Missing: `!`-directives.

### 4.3 Defects and traps

- `ifeq (a,b)` takes the **else** branch when the values are equal. Use
  `ifeq "a" "b"`.
- `.PHONY`: a goal that is listed there while a file of that name exists
  **crashes** omake (page fault). `Maker.cpp` queues a null dependency node.
  **[src]** As a prerequisite of another target the phony target does not run.
- A single-suffix rule overflows the stack.
- `VAR=value` on the command line is taken as a goal.
- `+=` appends without a space.
- `::` runs only the first rule.
- A prerequisite with the **same** time as the target rebuilds it.
- `SHELL` is taken from the environment if set, else from `COMSPEC`. **[src]** A
  `SHELL=/bin/bash` inherited through wine or MSYS breaks every recipe.
- A first target such as `.POSIX:` becomes the default goal.
- A space-indented line is not a command.

## 5. Pelles C pomake

### 5.1 Command line

    POMAKE [ { /F makefile | /ACDEGIKNPQRST | target | macro=value } ... ]

`/A` build all, `/C` always use the shell, `/D` show time stamps, `/E`
environment wins, `/F` makefile, `/G` show includes, `/I` ignore errors, `/K`
keep going, `/N` no execution, `/P` show macros and rules, `/Q` question, `/R`
no predefined rules, `/S` silent, `/T` touch. Letters are case-insensitive and
`-` works as well as `/`. `/nologo` is accepted and not documented. **[code]**

### 5.2 Syntax

- `#` comment. `^` takes the next character literally, so `^#` is a `#`, and
  `\#` is not. A final `\` continues the line. **[code]**
- Macros: `name=text`, `name+=text` (no space added). `$(name)`, `${name}`, `$X`,
  `$(name:old=new)`. No nesting and no functions.
- Directives, `!` in the first column, not case-sensitive: `!include`, `!if`,
  `!ifdef`, `!ifndef`, `!elseif`, `!elseifdef`, `!elseifndef`, `!else`, `!else
  if|ifdef|ifndef`, `!endif`, `!undef`, `!message`, `!error`. **[man]**
  **[code]**
- `!if` expressions: C integer and string operators, `defined(X)`, `exist(X)`,
  `[command]` for an exit status. **[man]**
- Unknown GNU syntax (`ifeq`, `include`, `:=`, `?=`, `%.o:`) is **not an error**.
  It is read as an ordinary dependency line, and the first such line becomes the
  default target.

### 5.3 Rules

- `targets : prerequisites`, `*` and `?` wildcards. Repeated targets merge their
  prerequisites, the last command block wins (`::` too). **[man]**
- Inference rules `.x.y:` and `{srcdir}.x{objdir}.y:`, extensions listed in
  `.SUFFIXES`. **[man]**
- Predefined: `.c .cpp .cxx` to `.obj` and `.exe`, `.asm.obj`, `.rc.res`, with
  `CC=cc CPP=cl CXX=cl LINK=polink AR=polib AS=poasm RC=porc`. `MAKE`,
  `MAKEDIR`.
- `.INIT`, `.DONE`, `.DEFAULT`, `.IGNORE`, `.SILENT`, `.PHONY`, `.SUFFIXES`,
  `.RESPONSE` (reserved). A target named `all` is phony by itself. **[man]**
- `.DEFAULT` also runs for a target that has prerequisites but no commands.
- The manual says an equal time stamp rebuilds. It did not in the probe.

### 5.4 Commands

- Prefixes: `-`, `-N` (ignore up to exit code N), `+` shell, `@` silent, `!` once
  per file of `$**` or `$?`.
- `$@` target, `$*` base name, `$**` all prerequisites, `$?` newer ones, `$!`
  first one, `$<` source in inference rules only. `$(@D) $(@F) $(@B) $(@R)`.
- `%s` and `%|dpfeF` give parts of the target name, `%%` is a `%`. **[man]** A
  literal `%VAR%` of the shell is rejected.
- Inline files: `<<[name]` ... `<<[KEEP|NOKEEP] [UNICODE]`.
- `set` is handled by make, and only to assign.

## 6. A makefile all three read

    CC = dmc

    all : hello.exe

    hello.exe : hello.obj
    	$(CC) hello.obj

    hello.obj : hello.c
    	$(CC) -c hello.c

- Define macros above their use, with `=` only.
- Explicit rules, or `.c.obj:` rules with an explicit default goal. OM and PO
  need `.SUFFIXES` to name `.obj`; DM would take `.SUFFIXES:` as a target, so
  such a makefile needs a goal on the command line or `all` first.
- Put a space before the colon, start commands with a tab, end the file with a
  newline, and end no line in `!`.
- No conditionals: DM has none, and OM and PO share no syntax for them.
