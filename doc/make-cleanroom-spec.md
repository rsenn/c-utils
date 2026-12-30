# make: clean-room behaviour specification (Borland MAKE 5.2 compatible)

## 0. About this document

This describes the observable behaviour of Borland MAKE 5.2 (the `make.exe`
of Borland C++ 5.5, 2000). It is meant as input for an independent
implementation, a `make` builtin in shish, and as a source of ideas for
`genmakefile`.

It contains behaviour only: no code, no internal names, no internal layout.
Whoever implements from it should work from this document alone and must not
have read a disassembly or decompilation of the original.

Each statement is marked:

- [R] observed by running the program (under wine)
- [D] read from static analysis only, not confirmed by running
- [I] inferred

Where a statement has no mark, the mark of its section heading applies.
Sections 14 and 15 are recommendations, not behaviour of the original.

## 1. Invocation [R]

    make [options] [name=value ...] [target ...]

- Options start with `-` or `/`. [D for `/`]
- A trailing `-` turns a switch off (`-l-`, `-o-`).
- `-h` or `-?` print the syntax. An unknown option prints
  `Incorrect command line argument: -x`, then the syntax, and exits with 0.
- A banner with the version is printed, also with `-s`.
- Targets are built in the order given. Without a target the first explicit
  target of the makefile is built. A dependency shared by several targets is
  built once.
- Without `-f` the file `makefile` is used, then `makefile.mak`. If neither
  exists but the built-in rules were loaded, make runs with the implicit
  rules only, so `make t.obj` works in an empty directory.
  Otherwise: `Unable to open makefile`.

Order of start-up: predefined macros, command line options, environment
import, built-in rules file, makefile, build. Options are processed before
the makefile is read, so directives in the makefile override them.

### 1.1 Options

| option | meaning |
|---|---|
| `-B` | build everything regardless of time stamps |
| `-a` | check the dependencies recorded in object files (section 11) |
| `-c` | cache those recorded dependencies [D] |
| `-D name[=value]` | define a macro |
| `-U name` | undefine a macro [D] |
| `-I dir` | search directory for `!include` |
| `-f file` | read this makefile |
| `-d...` | accepted, takes a string; effect not characterized [D] |
| `-e` | environment macros override the makefile |
| `-i` | ignore exit statuses |
| `-K` | keep temporary (in-line) files |
| `-l` | allow long command lines (on by default) |
| `-m` | print the time stamp of each file while checking |
| `-n` | print the commands, do not run them |
| `-N` | NMAKE compatibility; implies `-K` |
| `-p` | print all macros and rules |
| `-q` | run nothing; exit status 1 if a target is out of date |
| `-r` | do not read the built-in rules file |
| `-s` | do not print commands |
| `-W` | write a copy of make with the current switches as defaults [D] |
| `-o` | switch off `$X` without parentheses (on by default) |
| `-b`, `-S`, `-u` | accepted switches, undocumented, not characterized |

`-p` prints the whole environment, because the environment is imported as
macros. An implementation should not copy that without thought: the output
routinely contains credentials.

The set switches are visible as the macro `MAKEFLAGS`: their letters joined
with ` -`, without a leading dash, with a trailing blank, for instance
`K -l -o -s `.

### 1.2 Exit status

| status | when |
|---|---|
| 0 | success; also a circular dependency and a bad option |
| 1 | failed command, fatal message, errors in the makefile, `-q` with something out of date, interrupt |

## 2. Lexical rules

- A `#` starts a comment, except inside `"..."`. [R]
- A backslash at the end of a line joins it with the next one and becomes a
  blank. This also applies to `DIR=src\`, which swallows the next line. [R]
- Runs of blanks outside quotes are collapsed to one. [D]
- Outside quotes `^x` stands for the character x, so `^#` is a literal `#`.
  `\#` does the same for `#`. [R]
- A CR is ignored. Ctrl-Z ends the file. [D]
- `%%` becomes `%` only with `-N`. [R]
- A rule line is limited to 32768 characters:
  `Rule line too long`. [D]

A line is one of: empty or comment, directive (first non-blank is `!`),
command (starts with a blank or tab), macro assignment (`name = value`),
dependency line (contains a `:` followed by a blank or the end of the line).
The requirement of a blank after the colon is what allows `c:\dir\file`.

## 3. Macros [R]

### 3.1 Definition and expansion

- `name = value`. Blanks around `=` do not belong to name or value. There is
  no `:=`, `+=` or `?=`.
- Names are case sensitive and significant to 32 characters.
- References are `$(name)`, `${name}` and, unless `-o` is set, `$X` for a one
  letter name. `$$` is a literal `$`.
- Expansion is lazy: the value is expanded where it is used.
- An undefined macro expands to nothing.
- `name =` with an empty value leaves the macro defined: `!ifdef` and
  `$d(name)` are true.

### 3.2 Precedence

From weakest to strongest:

1. built-in rules file
2. command line `name=value` and `-Dname=value`
3. environment
4. makefile

The command line is therefore only a default: an assignment in the makefile
replaces `make A=x` and `make -DA=x`. This is the opposite of POSIX make.
With `-e` the environment wins over the makefile.

With `-e` the environment also wins over the command line.

When the makefile redefines a macro that exists in the environment, the
environment of the started commands is updated too.

### 3.3 Predefined

| name | value |
|---|---|
| `MAKE` | `make` |
| `MAKEDIR` | directory of the make executable |
| `MAKEFLAGS` | see 1.1 |
| `__MAKE__` | `0x0520` |
| `__DPMI32__` | `1` |

Every environment variable is a macro as well.

### 3.4 Substitution

`$(name:search=replace)` replaces every occurrence of `search` in the value,
not only suffixes. It is case sensitive. The matcher does not backtrack: with
`.c=.o` the value `a..c ab.c A.C` becomes `a..c ab.o A.C`. Do not copy the
missed match; specify ordinary left-to-right replacement.

Search and replacement are limited to 511 characters [D]. A missing `=` gives
`Bad macro output translator`, a missing `)` gives
`')' missing in macro invocation`.

## 4. Automatic macros [R]

For an explicit rule with target `out\a.tgt` and dependencies `dep1 dep2`:

| macro | value |
|---|---|
| `$@` | `out\a.tgt` |
| `$<` | `out\a.tgt` (the target, not a dependency) |
| `$*` | `out\a` |
| `$&` | `a` |
| `$.` | `a.tgt` |
| `$:` | `out\` |
| `$**` | all dependencies, with surrounding blanks |
| `$?` | the newer dependencies; all of them with `-B` or a missing target |

For an implicit rule building `x.obj` from `src\x.c`:

| macro | value |
|---|---|
| `$<` | `src\x.c` |
| `$@` | `x.obj` |
| `$*` | `src\x` |
| `$&` | `x` |
| `$.` | `x.c` |
| `$:` | `src\` |
| `$**`, `$?` | `src\x.c` |

So `$*`, `$&`, `$.` and `$:` are taken from the target in an explicit rule
but from the source in an implicit rule.

Modifiers in the form `$(@D)`: `D` drive and directory with the trailing
separator, `F` name and extension, `B` name without extension, `R` drive,
directory and name. For `out\a.tgt`: `out\`, `a.tgt`, `a`, `out\a`. They
work on `@`, `<`, `*`, `&`; they have no effect on `$(**F)`, and `$(?D)`
yields only blanks.

`$d(name)` is 1 if the macro is defined, else 0. Without parentheses `$d` is
not special in this sense.

## 5. Rules

### 5.1 Explicit rules [R]

    target [target ...] : [dependency ...]
    <blank>command
    <blank>command

- There is no `; command` on the dependency line.
- A command must start with a blank or tab. A command in column 0 gives
  `Command syntax error`.
- Blank lines, comments and directives may stand between commands.
- Several targets on one line share the rule.
- Several `:` lines for one target add up their dependencies. Only one of
  them may have commands: `Too many rules for target 'a'`.
- `::` rules for one target are independent: each has its own dependencies
  and commands and runs only if its own dependencies are newer.
- Mixing `:` and `::` for one target is an error:
  `Use of : and :: dependents for target 'x'`.
- `*` and `?` in dependencies are expanded when the line is read. No match is
  an error: `No match found for wildcard '...'`.

### 5.2 Implicit rules [R]

    .src.obj:
    <blank>command

    {srcdir}.src{objdir}.obj:
    <blank>command

- The second form finds sources in `srcdir` and builds targets in `objdir`.
- Implicit rules chain: with `.y.c` and `.c.obj` an `.obj` is made from a
  `.y`.
- A target that has dependencies but no commands, or a bare `x.obj:`, also
  gets an implicit rule search.
- An implicit rule cannot have several paths:
  `Cannot have multiple paths for implicit rule`. [D]

### 5.3 Choosing among implicit rules

This part is subtle. [D, with the cases below confirmed]

- A suffix gets a rank the first time it appears in a `.SUFFIXES` line;
  earlier means stronger. Later `.SUFFIXES` lines add new suffixes and do not
  move old ones. An empty `.SUFFIXES:` forgets all ranks. At most 255 are
  ranked.
- A rule is placed among the others by the rank its source suffix has at the
  moment the rule is defined. The order is not revised later.
- Among rules of equal or no rank the one defined later wins.
- Redefining an existing rule keeps its place.

Confirmed without built-in rules [R]: with the rules for `.c` and `.asm`
defined in that order, `.asm` wins; in the other order, `.c` wins; with
`.SUFFIXES: .asm .c` in front, `.asm` wins.

A cleaner design with the same visible result for normal makefiles: keep the
rules unordered and choose at build time by rank, then by latest definition.

### 5.4 Path search [R]

    .path.ext = dir1;dir2
    target : {dir1;dir2}name

The first searches the directories for dependencies with that suffix, the
second for this one dependency.

## 6. Directives

A directive line starts with `!`; blanks before and after the `!` are
allowed, as is a trailing comment. [R]

| directive | meaning |
|---|---|
| `!if expr`, `!elif expr`, `!else`, `!endif` | conditional |
| `!ifdef name`, `!ifndef name` | macro defined or not |
| `!include "file"`, `<file>`, `file` | read a file |
| `!undef name` | forget a macro |
| `!error text` | stop with `Fatal file line: Error directive: text` |
| `!message text` | print text |
| `!cmdswitches +x -x` | turn switches on or off |

- `!include` searches the current directory, then the `-I` directories, for
  all three spellings. Recursion is fatal:
  `Cycle in include files: 'file'`.
- `!cmdswitches` takes effect while reading, but commands run after the whole
  file is read, so the last setting applies to all of them.
- Errors: `Unknown preprocessor statement`,
  `Misplaced else/elif/endif`,
  `Unexpected end of file in conditional started at line n`.
- Directives are processed inside rules and inside in-line files.
- The message table also names `elseif`. [D]

### 6.1 Expressions

Macros are expanded first, then the text is evaluated with 32-bit signed
integers. [R unless marked]

- Numbers: decimal, octal with a leading 0, hexadecimal with `0x`, optional
  `l` suffix. Character constants of one or two characters with C escapes.
- Strings `"..."` work only with `== != < > <= >=`. Comparing a string with a
  number is an error. A bare word is a string, so an unset name is not 0.
- Operators, from strong to weak, as in C:
  unary `- ! ~`; `* / %`; `+ -`; `<< >>`; `< > <= >=`; `== !=`; `&`; `^`;
  `|`; `&&`; `||`; `?:`.
- `&&` and `||` do not short-circuit: `0 && 1/0` is `Division by zero`.
- Functions: `defined(name)`, `$d(name)`, `exist(file)`, `exists(file)`.
- A wrong expression is reported, counted as an error and taken as false.

`exist` is broken in 5.2 [R]: the opening parenthesis becomes part of the
file name, so `exist(foo)` asks whether a file `(foo` is missing and is true
in practice for every argument. Creating a file named `(foo` makes it false.
Implement the intended meaning (true if `foo` exists); a makefile that relies
on the original behaviour can hardly exist.

## 7. Special targets [R]

Each can be written with or without the colon and negated with a `no` after
the dot (`.nosilent`). The last one read wins.

| target | meaning |
|---|---|
| `.autodepend` | as `-a` |
| `.cacheautodepend` | as `-c` |
| `.ignore` | as `-i` |
| `.silent` | as `-s` |
| `.keep` | as `-K` |
| `.swap` | accepted, no effect on a current system [I] |
| `.precious: list` | do not delete these targets on failure |
| `.phony: list` | run even if a file of that name is up to date |
| `.suffixes: list` | section 5.3 |
| `.path.ext = list` | section 5.4 |

## 8. Build algorithm

- Depth first. The result for each target is kept, so it is checked once.
  [D]
- A target is out of date if it does not exist, if it is strictly older than
  its newest dependency, or with `-B`. Equal times are up to date. [R]
- Time stamps have 2 second granularity: a difference of 1 s does not
  rebuild, 2 s does. [R] A new implementation should use the full
  resolution of the system and keep "equal is up to date".
- A target that still has no file after it was handled counts as newer than
  any file, even one dated in the future. So a missing intermediate without
  commands makes its parents rebuild. [R]
- A dependency with no file, no rule, no commands and no dependencies is
  fatal: `'x' does not exist - don't know how to make it`. This includes a
  lone `all:`. [R]
- A makefile with macros only exits with 0 and prints nothing. [R]
- A cycle prints `Circular dependency exists in makefile` and the chain
  `a -> b -> a`, and exits with 0. [R] Exit with a failure instead.
- Errors found while reading are counted and reported as
  `*** n errors during make ***` with status 1 before anything is built. [R]

`-n` prints the commands with a leading tab. `-q` stops at the first out of
date target and prints nothing. `-m` prints each file with its time stamp
before looking at its dependencies. [R]

## 9. Command execution

### 9.1 Prefixes [R]

| prefix | meaning |
|---|---|
| `@` | do not print the command |
| `-` | ignore any exit status |
| `-N` | ignore exit statuses up to N |
| `&`, `!` | run once for each element of `$**` or `$?` in the command |

Prefixes can be combined (`@&echo $**`). Without `&` or `!` the whole list is
inserted.

### 9.2 Running [R unless marked]

- Each command is printed with a leading tab before it runs.
- `cd` and `chdir` are done by make itself and stay in effect for the
  following commands.
- `.com` and `.exe` programs are started directly, and make handles
  `<`, `>`, `>>` itself. Batch files and anything not found go to the command
  interpreter of `COMSPEC`. [D for the redirections]
- A command line is limited to 4096 characters with `-l`, to 127 without:
  `Command arguments too long`.

### 9.3 Failure [R]

- make prints an empty line and `** error N ** deleting TARGET`, deletes the
  target even if this run did not change it, and exits with 1. There is no
  keep-going mode.
- A `.precious` target is kept and no message is printed; the status is 1.
- On an interrupt the temporary files are removed and the status is 1. [D]

### 9.4 Batched commands [R]

In a command of an implicit rule, `{...}` marks the part that can be
repeated. Commands of consecutive targets with the same text before and
after the braces are merged into one:

    .c.obj:
            compiler {$< }

runs `compiler a.c b.c c.c` once instead of three commands.

## 10. In-line files [R unless marked]

    link @&&|
    a.obj b.obj
    | /trailing options

- `&&X` opens a file, where X is any delimiter character. The following lines
  go into it, macro expanded, until a line that starts with X.
- The `&&X` is replaced by the file name, and the rest of the closing line is
  appended to the command.
- Files are called `MAKE0000.@@@`, `MAKE0001.@@@`, ... and are deleted
  afterwards unless `-K` is set.
- Lines starting with `!` are still directives, unless `!` is the delimiter.
- A missing end gives `No terminator specified for in-line file operator`.
- Only with `-N`: the NMAKE forms `<<` and `<<name`, closed by `<<`,
  `<<KEEP` or `<<NOKEEP`.

## 11. Automatic dependencies

With `.autodepend` or `-a` make reads the object file of a target. Borland
compilers store there, in OMF comment records of class 0xE9, each included
file with its time stamp. The target is rebuilt if any recorded time differs
from the current one, newer or older. [R for the rebuild in both directions]

This works only with compilers that write such records. For shish the
portable equivalent is reading the `-MD` dependency files of gcc, clang and
tcc.

## 12. Built-in rules file [R]

The file `builtins.mak` is read before the makefile unless `-r` is given. It
is looked for in the current directory, then beside the make executable. [D]
It defines the tool macros (`CC`, `RC`, `AS`), rules from `.asm`, `.c`,
`.cpp` and `.rc`, and afterwards a `.SUFFIXES` line. Because that line comes
after the rules it does not reorder them.

An implementation should ship its own rules for its own platform.

## 13. Diagnostics

Two levels, both with file and line:

- `Fatal file line: message` stops at once with status 1.
- `Error file line: message` is counted and reading goes on.

Messages not mentioned above [D]: `Macro expansion too long`,
`If statement too long`, `Command too long`, `Bad undef statement syntax`,
`Cannot have path list for target`, `No macro before =`,
`Unable to execute command`, `Unable to redirect input or output`,
`Illegal option in CMDSWITCHES directive`, `Unknown CMDSWITCHES operator`,
`No closing quote`, `Colon expected`, `Expression syntax error in !if
statement`, `Illegal character in constant expression`.

## 14. Recommendations for a shish builtin

Start from POSIX make and add the Borland features that pay off. A makefile
written for POSIX should work unchanged.

Keep POSIX where Borland differs:

- command line macros override the makefile
- `$<` is the first prerequisite of an implicit rule, `$*` belongs to the
  target
- `;` commands on the rule line, `+=` `:=` `?=`
- suffix substitution only at the end of a word
- a cycle or a bad option is a failure; `-k` exists
- each command line runs in its own shell; do not make `cd` persist
- do not delete a target the failed command did not touch

Worth taking over:

- `!if` with C expressions, `!ifdef`, `!include`, `!error`, `!message`.
  Short-circuit `&&` and `||`, and make `exist()` work.
- `&&|` in-line files, implemented as temporary files
- batched `{$<}` commands for compilers that accept several sources
- the `&` prefix, one run per prerequisite
- the `D F B R` modifiers
- `{srcdir}.c{objdir}.o` rules for out of tree builds
- `.phony`, `.precious`, `.silent`, `.ignore` as POSIX already has them

Advantages of being a builtin: commands can run in the current process
without starting `/bin/sh`, using a subshell context per command line so that
`cd` and assignments do not leak. Builtins then cost no process at all.

Leave out: `-W`, `-o`, `-l`, `.swap`, `.cacheautodepend`, the OMF reader.

## 15. Ideas for genmakefile

- A Borland-flavoured output can use `!if` blocks for the toolchain choice,
  `{$<}` batches to call `bcc32` once for many sources, and `&&|` response
  files to stay below the command line limit of `tlink32`.
- In such output, macros meant to be set on the command line must not be
  assigned unconditionally, or the assignment wins. Guard them:

      !if !$d(PREFIX)
      PREFIX = c:\local
      !endif

- Do not use `exist()` in generated makefiles for this target.
- `.autodepend` makes header lists in the output unnecessary for the Borland
  compilers.
- Do not rely on time differences below 2 seconds.
- Keep macro names within 32 characters.

## 16. Test list for an implementation

Each line is a case a test suite should cover:

- precedence of command line, environment and makefile, with and without `-e`
- automatic macros in explicit and in implicit rules
- `::` rules of which only one is out of date
- missing intermediate target without commands
- equal time stamps
- implicit rule choice with two possible sources, both `.SUFFIXES` orders
- chained implicit rules
- in-line file with a macro, a directive and text after the closing line
- failed command: deletion, `.precious`, `-i`, `-N` prefix
- cycle detection
- expression precedence, string comparison, `exist`
