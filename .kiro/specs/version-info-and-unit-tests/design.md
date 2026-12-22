# Design Document

## Overview

This design covers issue #72 (single source of truth for the version) and issue #45 (unit tests for the business logic).

Key decisions:

1. **Version is resolved before `project()`.** A CMake module `cmake/Version.cmake` runs `git describe --tags --long --match "v[0-9]*.[0-9]*.[0-9]*"`, parses the result with one regex, and passes the numeric version to `project(... VERSION ...)`. The issue's snippet has a typo (`ifRev`) and fragile per-component regexes, so the parsing is rewritten as a single function, `frog_parse_git_describe`, that can be tested on its own.
2. **One template per consumer, all fed by CMake variables.** `configure_file` generates `version.h`, the Windows `.rc`, `config.xml`, and `packages.xml` in the build directory. The hard-coded text in `about.ui` is replaced by a value set from `version.h`. CPack and the macOS bundle read `PROJECT_VERSION`.
3. **Core library plus app.** The business logic (`huffmanencoding`, `huffmandecoding`, `prioqueue.h`, `huffmantree.h`) moves into a static library `frogarchiver_core`, linked by the app and by the tests. GUI sources stay in the app target.
4. **Qt Test plus RapidCheck.** Qt Test provides the runner, signal spies, and `QTemporaryDir`. RapidCheck (fetched with `FetchContent`, pinned to a commit, only when `FROG_BUILD_TESTS=ON`) provides generators and shrinking for property tests, with 100 or more iterations each.
5. **Fix defects that tests expose.** Reading the code shows four problems that block the requirements:
   - `HuffmanEncoding::encoder` and `HuffmanDecoding::decoder` call `exit(1)` on open failure.
   - `Queue::pop` and `Queue::head` call `exit(1)` on an empty queue.
   - A file with a single distinct byte value yields a one-leaf tree. The encoder writes no bits, and the decoder reads a bit and dereferences a null child pointer.
   - An empty input file leaves the queue empty before `pop`, and `totalsize` can be 0, which divides by zero in the progress calculation.

   `HuffmanEncoding` also keeps its bit-writer state in `static` members (`bit_pos`, `temp_char`), which leaks between runs. These become instance members.
6. **Archive format stays compatible.** The format described in Requirement 6.10 and 6.11 is unchanged. The single-leaf case is handled without new bytes: a one-leaf tree decodes by emitting that leaf's character `freq` times and consuming no bits.

## Architecture

```mermaid
flowchart TD
  subgraph CMake
    GIT[git describe] --> VR[cmake/Version.cmake]
    VR -->|FROG_VERSION, MAJOR.MINOR.PATCH| PRJ[project VERSION]
    VR --> CF[configure_file]
    CF --> VH[build/version.h]
    CF --> RC[build/FrogArchiver.rc]
    CF --> CX[build/config.xml]
    CF --> PX[build/packages.xml]
    PRJ --> CPK[CPack / macOS bundle]
  end
  subgraph Targets
    CORE[frogarchiver_core static lib]
    APP[frogarchiver app]
    TST[tests: Qt Test + RapidCheck]
  end
  VH --> APP
  RC --> APP
  CORE --> APP
  CORE --> TST
  TST --> CTEST[CTest]
  CTEST --> CI[GitHub Actions]
```

Directory layout after the change:

```text
CMakeLists.txt              resolves version, then project()
cmake/Version.cmake         frog_parse_git_describe, frog_resolve_version
src/CMakeLists.txt          core library, app target, configure_file calls
src/version.h.in            template for version.h
src/FrogArchiver.rc.in      icon + VERSIONINFO
src/config/config.xml.in    installer config template
src/packages/.../packages.xml.in
tests/CMakeLists.txt        FROG_BUILD_TESTS, RapidCheck, add_test
tests/tst_prioqueue.cpp
tests/tst_huffmantree.cpp
tests/tst_codec.cpp
tests/tst_version.cpp
tests/tst_about.cpp
tests/support/generators.h  RapidCheck generators
cmake/tests/                fixture helpers for version tests
```

## Components and Interfaces

### Version_Resolver (`cmake/Version.cmake`)

```cmake
# Pure function. Input is the text printed by `git describe --long`.
# Sets <prefix>_MAJOR, _MINOR, _PATCH, _COUNT, _VALID in the parent scope.
frog_parse_git_describe(<describe_string> <prefix>)

# Formats MAJOR.MINOR.PATCH[-COUNT] (suffix only when COUNT > 0).
frog_format_version(<major> <minor> <patch> <count> <out_var>)

# Runs git, calls the two functions, applies the fallback.
frog_resolve_version(<fallback> <source_dir>)
# Sets FROG_VERSION_NUMERIC (M.m.p), FROG_VERSION (user-facing),
# FROG_VERSION_MAJOR/MINOR/PATCH/COUNT.
```

Behavior:

- The accepted pattern is `^v([0-9]+)\.([0-9]+)\.([0-9]+)-([0-9]+)-g[0-9a-f]+$`. Anything else, including a bare hash from `--always`, sets `_VALID` to false.
- `frog_resolve_version` skips git when `${source_dir}/.git` does not exist or `find_package(Git)` fails. A non-zero git exit code (for example no matching tag) also selects the fallback.
- `project()` receives `FROG_VERSION_NUMERIC`. The fallback is a single `set(FROG_FALLBACK_VERSION 1.0.0)` line in the root `CMakeLists.txt`.
- The module prints `message(STATUS "Building Frog Archiver: ${FROG_VERSION}")`.
- Re-run on tag change: the module adds `.git/HEAD` and `.git/refs/tags` (when present) to `CMAKE_CONFIGURE_DEPENDS`, so the next build re-runs configure and regenerates the files.

### Generated files

| Template | Output (build dir) | Contents |
|---|---|---|
| `version.h.in` | `version.h` | `#define FROG_ARCHIVER_VERSION "@FROG_VERSION@"` |
| `FrogArchiver.rc.in` | `FrogArchiver.rc` | existing icon line plus a `VERSIONINFO` block using `@FROG_VERSION_MAJOR@,@FROG_VERSION_MINOR@,@FROG_VERSION_PATCH@,@FROG_VERSION_COUNT@` |
| `config.xml.in` | `config.xml` | `<Version>@FROG_VERSION_NUMERIC@</Version>` |
| `packages.xml.in` | `packages.xml` | `<Version>@FROG_VERSION_NUMERIC@</Version>` |

`install(FILES ...)` for installer metadata points at the build-directory copies. The icon path in the `.rc` template is absolute (via `@PROJECT_SOURCE_DIR@`) because the file is generated outside `src/`. The `.rc` is added to the app sources only when `WIN32`.

### App changes

- `main.cpp`: includes `version.h` and calls `QApplication::setApplicationVersion(QStringLiteral(FROG_ARCHIVER_VERSION))` right after constructing `QApplication`.
- `about.ui` and `about.cpp`: the version label in the `.ui` file becomes the placeholder `Version : %1`. `About::About` calls `ui->versionLabel->setText(tr("Version : %1").arg(QCoreApplication::applicationVersion()))`. This requires naming the label (`versionLabel`) in the `.ui` file. Translations in `i18n/*.ts` are refreshed with `lupdate`.
- macOS: `MACOSX_BUNDLE_BUNDLE_VERSION` and `MACOSX_BUNDLE_SHORT_VERSION_STRING` are set from `FROG_VERSION_NUMERIC` and `FROG_VERSION`.
- CPack: `CPACK_PACKAGE_VERSION` is set to `FROG_VERSION_NUMERIC` unless already provided.
- `FrogArchiver.pro`: any version line is removed. The file is kept only as a build fallback for Qt Creator users.

### Core library (`frogarchiver_core`)

Sources: `huffmanencoding.{h,cpp}`, `huffmandecoding.{h,cpp}`, `huffmantree.h`, `prioqueue.h`. Links `Qt::Core`. The app links `frogarchiver_core`. AUTOMOC is enabled for it because both codec classes use `Q_OBJECT`.

### Huffman_Encoder and Huffman_Decoder changes

New signal on both classes:

```cpp
void errorOccurred(QString message);
```

New behavior:

| Condition | Result |
|---|---|
| Output file cannot be opened | `errorOccurred`, then `setEnabled(true)`, return |
| Input file cannot be opened | `errorOccurred`, then `setEnabled(true)`, return, partial output removed |
| Input file empty | A header is written with an all-zero frequency table and no data bytes. Progress division uses `max(totalsize, 1)`. |
| Single distinct byte | The tree is a single leaf. The encoder writes no data bits and no EOF padding. The decoder, on seeing exactly one non-zero frequency, writes that byte `freq` times without reading bits. |
| Archive cannot be opened (decoder) | `errorOccurred`, then `setEnabled(true)`, return |
| Truncated or malformed archive (decoder) | Every `get` is checked. On stream failure, a missing terminator, or a name length over 4096, the decoder emits `errorOccurred`, then `setEnabled(true)`, removes the partial output file, and returns. |
| All-zero frequency table (decoder) | An empty output file is created. |

The decoder also rejects names that contain `/`, `\`, or `..` after unescaping, so extraction cannot write outside the chosen directory. This is a small security hardening that falls out of the malformed-archive handling.

`HuffmanEncoding::bit_pos` and `temp_char` become non-static private members, reset at the start of `encoder()`. The public static declarations are removed. No other file references them (checked with a search of `src/`).

`CompressWindow` and `ExtractWindow` connect `errorOccurred` to `textEdit->append` so the user sees the message. Requirement 7.7 is met because every error path emits `setEnabled(true)`, and the windows already connect that signal to their buttons.

### Priority_Queue change

`pop()` and `head()` on an empty queue throw `std::out_of_range` instead of calling `exit(1)`. Callers inside the codecs never hit this path after the fixes above. The copy constructor and assignment operator are currently empty stubs. They are declared deleted, since nothing copies queues and a stub that does nothing is unsafe. The destructor is unchanged because the queue does not own its items.

### Test support

`tests/support/generators.h` provides:

- `genBytes(maxLen)`: random byte vectors, with a bias toward a small alphabet, one-byte inputs, and one repeated byte.
- `genFileSet`: one to five files with distinct names (letters and digits, 1 to 12 characters).
- `genDescribe`: `v<M>.<m>.<p>-<N>-g<hex>` strings with numbers from 0 to 999.

## Data Models

### Archive layout (unchanged)

```text
byte 0                    file count (0..255)
per file:
  '\\' name bytes '\\'
  256 x uint32 big-endian  frequency of byte value 0..255
  bit-packed code stream   MSB first, final byte zero-padded
```

### Version_Info

```text
FROG_VERSION_MAJOR, _MINOR, _PATCH   integers
FROG_VERSION_COUNT                   commits since tag (0 at tag, 0 for fallback)
FROG_VERSION_NUMERIC                 "M.m.p"
FROG_VERSION                         "M.m.p" or "M.m.p-N"
```

## Error Handling

- CMake: no tag, no git, or no repository selects the fallback. The configure step never fails because of version lookup.
- Codecs: all error paths emit `errorOccurred` and `setEnabled(true)`, and never call `exit`.
- Queue: throws `std::out_of_range`.
- Tests that need an unwritable path use a path inside a non-existent directory so they behave the same on Windows, Linux, and macOS.

## Testing Strategy

The property-based library is **RapidCheck** (C++). Each property test runs at least 100 iterations (`RC_PARAMS="max_success=100"` is set as the default in a shared helper) and logs the seed on failure. Each test carries a comment tag in the form `Feature: version-info-and-unit-tests, Property N: <title>`.

Test executables, all run under CTest with `QT_QPA_PLATFORM=offscreen`:

| Executable | Contents |
|---|---|
| `tst_prioqueue` | Properties 2, 3, plus example cases 4.2 and 7.6 |
| `tst_huffmantree` | Properties 4, 5, 6, 7, plus examples for 5.1, 5.4, 5.6 |
| `tst_codec` | Properties 8 to 11, plus the edge cases (all 256 bytes, one repeated byte, one-byte file, empty file), signal examples, and error examples |
| `tst_version` | Property 1 via `cmake -P` on a small script that includes `Version.cmake`, and fixture-repository examples for 1.4, 1.6, 1.7, 8.5 |
| `tst_about` | Example for 2.4 using the About dialog under the offscreen platform |

Non-property checks:

- **Smoke (CTest or script):** requirements 2.5, 2.10, 3.1 to 3.6, 8.1 to 8.3. Static grep checks run as a CTest case, and workflow requirements are verified by inspection of the YAML and a CI run.
- **Integration (CI only):** requirements 2.6, 2.7, 2.8, 2.11, 8.4. The CI matrix builds packages and the release job checks the package file name against the tag.
- **Fixture repositories:** `tst_version` creates temporary git repositories with `git init`, `git commit --allow-empty`, and `git tag`. Tests skip with `QSKIP` when git is not on `PATH`. Requirement 1.5 (no git executable) is covered by setting `CMAKE_DISABLE_FIND_PACKAGE_Git=ON` in the helper script.

CI changes (`.github/workflows/main.yml`):

- `actions/checkout` uses `fetch-depth: 0` and `fetch-tags: true`. The same applies to `release.yml`.
- Configure with `-DFROG_BUILD_TESTS=ON`, then run `ctest --test-dir build -C Release --output-on-failure` before the package step.
- No `xvfb` is needed on Linux because the tests use the Qt offscreen platform.

## Correctness Properties

*A property is a characteristic that should hold across all valid executions. It is a formal statement that tests can check automatically.*

### Property 1: Version parsing and formatting

*For any* describe string of the form `v<M>.<m>.<p>-<N>-g<hex>` with non-negative integers M, m, p, N, `frog_parse_git_describe` SHALL return M, m, p, and N, and the formatted version SHALL equal `M.m.p` when N is 0 and `M.m.p-N` when N is greater than 0.

**Validates: Requirements 1.1, 1.2, 1.3**

### Property 2: Queue drains in sorted order

*For any* list of integers and *for any* branching factor, pushing every item and then popping until empty SHALL return the items in non-decreasing order, SHALL return exactly the pushed multiset, and SHALL leave the queue empty. This holds for lists longer than the initial capacity and for branching factors below 2.

**Validates: Requirements 4.1, 4.3, 4.4, 4.5, 4.6**

### Property 3: Head is the minimum and does not remove

*For any* non-empty queue, `head` SHALL return the smallest pushed item, and calling it SHALL not change the queue contents.

**Validates: Requirements 4.7**

### Property 4: Tree setters and getters round trip

*For any* frequency and character, setting them on a tree SHALL make the getters return the same values.

**Validates: Requirements 5.2**

### Property 5: Tree comparison follows frequency

*For any* two trees with root frequencies a and b, each comparison operator SHALL give the same result as the corresponding comparison of a and b.

**Validates: Requirements 5.3**

### Property 6: Code lookup round trip

*For any* multiset of byte frequencies with at least two distinct bytes, building a Huffman tree and then, for each present byte, computing its code with `huffman` and passing it to `get_huf_char` SHALL return true and the same byte.

**Validates: Requirements 5.4, 5.5**

### Property 7: Character formatting

*For any* byte value, `print_char` on a leaf holding it SHALL return `/` followed by three octal digits when the byte is a control character or space, and the character itself otherwise.

**Validates: Requirements 5.7, 5.8**

### Property 8: Compression round trip

*For any* non-empty set of one to five files with distinct names and arbitrary non-empty byte content (the generator is biased toward one distinct byte, one byte total, and all 256 values), compressing them and then extracting the Archive SHALL produce files with the same names and byte-identical content.

**Validates: Requirements 6.1, 6.2, 6.3, 6.4, 6.5**

### Property 9: Archive header structure

*For any* generated file set, the first byte of the Archive SHALL equal the file count, and each per-file header SHALL contain the file name between backslashes followed by 256 big-endian 4-byte counts equal to the actual byte frequencies of that file.

**Validates: Requirements 6.10, 6.11**

### Property 10: Progress is monotonic

*For any* generated file set, the sequence of `progressCounted` values emitted during compression SHALL be non-decreasing and SHALL end at 100.

**Validates: Requirements 6.7, 6.8**

### Property 11: Malformed archives never terminate the process

*For any* valid Archive truncated at any offset, and *for any* Archive with a random byte replaced, extraction SHALL return normally and SHALL emit either `errorOccurred` or `setEnabled(true)` as its last signal, with no file written outside the destination directory.

**Validates: Requirements 7.4, 7.5, 7.7**

## Requirement Coverage

| Requirement | Covered by |
|---|---|
| 1.1 to 1.3 | Property 1 |
| 1.4 to 1.8 | `tst_version` fixture examples and a configure log check |
| 2.1 to 2.5, 2.9 | Generated-file checks and `tst_about` |
| 2.6 to 2.8, 2.11 | CI integration builds |
| 2.10 | Smoke grep |
| 3.1 to 3.6 | Smoke checks and CTest registration |
| 4.1, 4.3 to 4.7 | Properties 2 and 3 |
| 4.2, 7.6 | Examples in `tst_prioqueue` |
| 5.1, 5.6 | Examples in `tst_huffmantree` |
| 5.2, 5.3, 5.4, 5.5, 5.7, 5.8 | Properties 4 to 7 |
| 6.1 to 6.5 | Property 8 plus explicit edge cases |
| 6.6, 6.9 | Examples in `tst_codec` |
| 6.7, 6.8 | Property 10 and an example |
| 6.10, 6.11 | Property 9 |
| 7.1 to 7.3 | Examples in `tst_codec` |
| 7.4, 7.5, 7.7 | Property 11 plus examples |
| 8.1 to 8.3 | Workflow inspection and CI run |
| 8.4 | Release job check |
| 8.5 | `tst_version` fixture examples |
