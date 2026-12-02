# hgen

A small, work-in-progress C header generator. Given a C source file, `hgen`
strips comments and string/char literals, finds the top-level declarations, and
generates a matching `.h` file containing the public function prototypes and
the struct declarations those prototypes use. Those structs are then removed
from the `.c` file, which gains an `#include` of its new header.

## Current state

Working:

- Reading a `.c` file from disk.
- Stripping `//` and `/* ... */` comments, plus the contents of string and char
  literals (newlines are kept so line positions are preserved).
- Skipping preprocessor directives, tracking brace depth to find top-level
  declarations, and splitting declarations on `;`.
- Generating a header with public function prototypes and the struct
  declarations they use (private structs stay in the `.c`).
- Creating a missing header, or updating only the generated block of an
  existing one while keeping its guard, includes and structs.
- Moving those structs out of the `.c` file.
- Checking whether the `.c` already includes its `.h`; adding
  `#include "file.h"` only when it is missing, otherwise skipping it.
- Printing one status line per file; dumping the generated header to stdout
  with `--verbose`, or previewing all writes with `--dry-run`.
- Reading `.hgen/config` so headers can be written into a project subdirectory
  such as `include/`.

## Building

Requires a C11 compiler and `make`.

```sh
make            # builds build/hgen
make test       # builds and runs all tests, including golden-header diffs
make test-sanitize  # same, with AddressSanitizer and UBSan
make clean      # removes the build directory
```

Compilation uses `-Wall -Wextra -Werror -std=c11`. `CC`, `CFLAGS`, `CPPFLAGS`,
and `LDFLAGS` can be overridden in the usual way. `make test` runs the CLI on
disposable copies of the fixtures, so tracked sources are never modified.

## Usage

```sh
./build/hgen file.c                # one status line on stderr
./build/hgen --verbose file.c      # also dump the generated header to stdout
./build/hgen --dry-run file.c      # preview header and source writes; change nothing
```

For example, running it on the included fixture:

```console
$ ./build/hgen tests/kmp_search.c
#ifndef HGEN_KMP_SEARCH_H
#define HGEN_KMP_SEARCH_H

typedef struct {
  int *table;
  int len;
} KmpTable;

/* --- BEGIN PROTOTYPES (auto-generated, do not edit) --- */
KmpTable *kmp_build(const char *pat);
int kmp_search(const KmpTable *t, const char *pat, const char *text);
void kmp_free(KmpTable *t);
/* --- END PROTOTYPES --- */

#endif /* HGEN_KMP_SEARCH_H */
```

The same text is written to `tests/kmp_search.h`, and the public `KmpTable`
definition is removed from `tests/kmp_search.c`. The source is then checked for
an include of its header: `#include "kmp_search.h"` is added only if it is not
already there, otherwise nothing is inserted.

If the header already exists, it is not regenerated from scratch. Instead,
everything between the BEGIN and END markers is replaced with the current
prototypes, while the include guard, includes and struct definitions above the
markers (and the `#endif` below them) are preserved. Any duplicate END markers
left by older runs are collapsed into one. The source is updated the same way
as for a new header.

The include guard is derived from the header's basename with a deliberate
`HGEN_` prefix: `tests/kmp_search.c` produces `HGEN_KMP_SEARCH_H`. The prefix
avoids collisions with user-written guards and keeps the guard a valid C
identifier even when the filename starts with a digit (`1counter.c` produces
`HGEN_1COUNTER_H`).

### Project commands

hgen can also operate on whole directories:

```sh
./build/hgen sync              # sync the current directory tree
./build/hgen sync src/         # sync src/ and its subdirectories
./build/hgen --dry-run sync    # preview all writes; change nothing
./build/hgen --verbose sync    # one status line per file on stderr
./build/hgen init              # create .hgen/ and .hgenignore here
./build/hgen init <path>       # create them in <path>
```

`sync` walks the target tree recursively. For every `.c` file it runs the
generate/update pipeline and reports create/update/skip/error counts on stderr.

**Finding the project root.** For a directory target, `sync` looks for the
nearest parent folder (starting at the target itself) that contains a `.hgen/`
directory, created by `hgen init`. That folder's `.hgenignore` supplies the
ignore rules for the whole walk. If no `.hgen/` is found anywhere up to the
filesystem root, built-in defaults are used and a hint is printed on stderr.

### Ignoring files (.hgenignore)

A `.hgenignore` file in the project root tells `sync` which entries to skip.
Its format:

- Blank lines and `#` comment lines are skipped.
- A bare name (e.g. `build`) skips that file or directory name everywhere.
- A name ending in `/` (e.g. `build/`) skips only directories of that name.
- `*` matches any run of characters (e.g. `*.o` skips every object file).
- Matching is against the entry name (`d_name`), not the full path.

If `.hgenignore` does not exist, built-in defaults are used:
`.git`, `.hgen`, `build`, `node_modules`. Nothing is written to disk in that
case — no `.hgen/` or `.hgenignore` is created automatically.

The rules are loaded once per walk, at the root, and passed down through the
recursive directory traversal.

### Configuration (.hgen/config)

Project-wide settings live in `.hgen/config`. Lines use `key = value`; blank
lines and lines starting with `#` are skipped, and unknown keys are ignored.
The only key for now is `header_dir`:

```ini
# Write generated headers into <root>/include/<name>.h
header_dir = include
```

The value is relative to the project root and may contain subdirectories
(`header_dir = generated/include`). Absolute paths and paths containing a
`..` component are rejected. If the file or key is absent, headers stay next
to their `.c` file. Missing directories are created when a header is written;
`--dry-run` still creates nothing.

## Project layout

- `src/cli/` — command-line interface: `main.c` entry point, `cmd.c`/`cmd.h`
  argument parsing and dispatch, `cmd_sync.c`/`cmd_sync.h` the sync command,
  `cmd_init.c`/`cmd_init.h` the init command.
- `src/core/` — low-level utilities with no internal deps: `buf.c` growable
  output buffer, `fileio.c` reading/writing whole files, `strip.c` comment and
  string/char-literal stripping state machine.
- `src/scan/` — top-level declaration scanner (`scan.c`/`scan.h`), producing the
  `Item`/`ItemList` used by every later stage.
- `src/pipeline/` — the generation pipeline: `structs.c` public/private struct
  detection, `header.c` guard generation, header rendering and in-place updates,
  `source.c` struct removal and `#include` detection/insertion in the `.c`.
- `src/sync/` — per-file orchestration (`sync.c`/`sync.h`): strip → scan →
  header → source, with create/update/skip reporting.
- `src/project/` — directory walking, ignore rules and configuration
  (`project.c`/`project.h`, `ignore.c`/`ignore.h`, `config.c`/`config.h`):
  `project_walk` traverses a tree, `ignore_load` parses `.hgenignore`,
  `ignore_match` decides whether to skip an entry, and `config_load` reads
  `.hgen/config`.
- `tests/` — unit tests (`test_*.c` + `test.h`), integration fixtures under
  `tests/fixtures/`, and golden expected outputs under `tests/expected/`.
- `build/` — build output (gitignored).

## Known limitations

- Updating an existing header only refreshes the prototype block: newly added
  public structs are not copied into a header that already exists.
- No special handling yet for multi-line macros, complex function pointers, or
  declarations spanning preprocessor conditionals.
- Structs using `size_t` gain an automatic `#include <stddef.h>`; other types
  needed by an emitted struct must be supplied by the includer.
- Public/private detection is a heuristic: a struct is considered public when
  its tag or typedef alias appears in a prototype. A name used coincidentally
  in both a private struct and a public signature may be moved by mistake.
