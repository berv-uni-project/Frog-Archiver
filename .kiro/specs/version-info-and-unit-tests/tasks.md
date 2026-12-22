# Implementation Plan: Version Info and Unit Tests

## Overview

The work has two parts. First, resolve the version once in CMake and feed it to every consumer (issue #72). Second, move the business logic into a core library, fix the defects that block testing, add Qt Test and RapidCheck tests, and run them in CI (issue #45). The implementation language is C++17 with Qt6 and CMake.

## Tasks

- [x] 1. Add the version resolver
  - [x] 1.1 Create `cmake/Version.cmake`
    - Implement `frog_parse_git_describe`, `frog_format_version`, and `frog_resolve_version` as described in the design
    - Use `git describe --tags --long --match "v[0-9]*.[0-9]*.[0-9]*"` and one regex for parsing
    - Fall back to the given version when `.git` is missing, git is not found, git exits non-zero, or the output does not match
    - Print the resolved version with `message(STATUS ...)`
    - Add `.git/HEAD` and `.git/refs/tags` to `CMAKE_CONFIGURE_DEPENDS` when they exist
    - _Requirements: 1.1, 1.2, 1.3, 1.4, 1.5, 1.6, 1.7, 1.8, 2.11_
  - [x] 1.2 Use the resolver in the root `CMakeLists.txt`
    - Set `FROG_FALLBACK_VERSION` to `1.0.0`, include the module, and call `frog_resolve_version` before `project()`
    - Pass `FROG_VERSION_NUMERIC` to `project(... VERSION ...)`
    - _Requirements: 1.1, 1.4, 2.8_

- [x] 2. Propagate the version to every consumer
  - [x] 2.1 Add templates and `configure_file` calls
    - Create `src/version.h.in`, `src/FrogArchiver.rc.in` (icon plus `VERSIONINFO`), `src/config/config.xml.in`, and `src/packages/org.berviantoleo.frogarchiver/packages.xml.in`
    - Generate the outputs into the build directory and add that directory to the app include path
    - Add the generated `.rc` to the app sources on Windows only
    - Point the installer metadata `install(FILES ...)` at the generated copies and delete the old hard-coded `config.xml` and `packages.xml`
    - _Requirements: 2.1, 2.2, 2.6, 2.9_
  - [x] 2.2 Show the version in the application
    - In `main.cpp`, call `QApplication::setApplicationVersion` from `FROG_ARCHIVER_VERSION`
    - In `about.ui`, name the version label `versionLabel` and remove the hard-coded number
    - In `about.cpp`, set the label from `QCoreApplication::applicationVersion()`
    - Refresh the `.ts` files in `src/i18n`
    - _Requirements: 2.3, 2.4, 2.5_
  - [x] 2.3 Set bundle and package versions
    - Set `MACOSX_BUNDLE_BUNDLE_VERSION` and `MACOSX_BUNDLE_SHORT_VERSION_STRING` from the resolved version
    - Set `CPACK_PACKAGE_VERSION` from `FROG_VERSION_NUMERIC`
    - Remove any version value from `src/FrogArchiver.pro`
    - _Requirements: 2.7, 2.8, 2.10_

- [x] 3. Split the business logic into a core library
  - [x] 3.1 Create `frogarchiver_core`
    - Build `huffmanencoding.cpp`, `huffmandecoding.cpp`, and their headers plus `huffmantree.h` and `prioqueue.h` as a static library linked to `Qt::Core`, with AUTOMOC on
    - Link the app target to the library and keep GUI sources in the app
    - Confirm the app still builds and the three installer and package paths are unchanged
    - _Requirements: 3.3_

- [x] 4. Fix defects that block testing
  - [x] 4.1 Make the priority queue report errors
    - Throw `std::out_of_range` from `pop` and `head` on an empty queue
    - Delete the copy constructor and assignment operator
    - _Requirements: 7.6_
  - [x] 4.2 Harden `HuffmanEncoding`
    - Move `bit_pos` and `temp_char` from static to private instance members and reset them at the start of `encoder()`
    - Add the `errorOccurred(QString)` signal, replace both `exit(1)` calls with error, `setEnabled(true)`, and return, and remove any partial output
    - Handle an empty input file with an all-zero frequency table, no data bytes, and progress division by `max(totalsize, 1)`
    - Handle a single distinct byte by writing no data bits
    - _Requirements: 6.4, 6.5, 7.1, 7.2, 7.3, 7.7_
  - [x] 4.3 Harden `HuffmanDecoding`
    - Add the `errorOccurred(QString)` signal and replace `exit(1)` with error, `setEnabled(true)`, and return
    - Check every stream read, reject names containing `/`, `\`, or `..` and names over 4096 bytes, and remove the partial output file on failure
    - For a tree with a single non-zero frequency, write that byte `freq` times without reading bits
    - For an all-zero frequency table, create an empty output file
    - _Requirements: 6.4, 6.5, 7.3, 7.4, 7.5, 7.7_
  - [x] 4.4 Show codec errors in the windows
    - Connect `errorOccurred` to the message area in `CompressWindow` and `ExtractWindow`
    - _Requirements: 7.7_

- [-] 5. Checkpoint: build and manual smoke
  - Build the app on the local platform, compress and extract a text file, a single-byte-repeated file, and an empty file
  - Confirm the About dialog version matches `git describe`
  - Ensure all tests pass, ask the user if questions arise.

- [x] 6. Add the test infrastructure
  - [x] 6.1 Create `tests/CMakeLists.txt`
    - Add the `FROG_BUILD_TESTS` option (default OFF) and `enable_testing()`
    - Fetch RapidCheck with `FetchContent` at a pinned commit
    - Add a helper that builds each `tests/tst_*.cpp` against `frogarchiver_core`, `Qt::Test`, and RapidCheck, sets `QT_QPA_PLATFORM=offscreen`, and registers it with `add_test`
    - Set the default RapidCheck iteration count to 100 in the shared helper
    - _Requirements: 3.1, 3.2, 3.4, 3.5_
  - [x] 6.2 Write `tests/support/generators.h`
    - Add `genBytes`, `genFileSet`, and `genDescribe` as described in the design
    - Add a `QTemporaryDir` wrapper so every test cleans its own files
    - _Requirements: 3.6_

- [ ] 7. Priority queue tests
  - [~] 7.1 Write `tests/tst_prioqueue.cpp` example cases
    - Cover push to empty, empty after last pop, and `pop` and `head` throwing on an empty queue
    - _Requirements: 4.2, 4.3, 7.6_
  - [~] 7.2 Write property test for sorted drain
    - **Property 2: Queue drains in sorted order**
    - **Validates: Requirements 4.1, 4.3, 4.4, 4.5, 4.6**
  - [~] 7.3 Write property test for head
    - **Property 3: Head is the minimum and does not remove**
    - **Validates: Requirements 4.7**

- [ ] 8. Huffman tree tests
  - [~] 8.1 Write `tests/tst_huffmantree.cpp` example cases
    - Cover a new tree with frequency 0 and no children, known codes for a small tree, and `get_huf_char` returning false for an internal node
    - _Requirements: 5.1, 5.4, 5.6_
  - [~] 8.2 Write property test for setters and getters
    - **Property 4: Tree setters and getters round trip**
    - **Validates: Requirements 5.2**
  - [~] 8.3 Write property test for comparison operators
    - **Property 5: Tree comparison follows frequency**
    - **Validates: Requirements 5.3**
  - [~] 8.4 Write property test for code lookup
    - **Property 6: Code lookup round trip**
    - **Validates: Requirements 5.4, 5.5**
  - [~] 8.5 Write property test for character formatting
    - **Property 7: Character formatting**
    - **Validates: Requirements 5.7, 5.8**

- [ ] 9. Encoder and decoder tests
  - [~] 9.1 Write `tests/tst_codec.cpp` example and edge cases
    - Cover repetitive text shrinking, all 256 byte values, one repeated byte, a one-byte file, an empty file, completion signals for both classes, and the error cases for unopenable input, output, and archive
    - Use `QSignalSpy` and call `encoder()` and `decoder()` directly so tests need no thread
    - _Requirements: 6.3, 6.4, 6.5, 6.6, 6.7, 6.9, 7.1, 7.2, 7.3, 7.4, 7.7_
  - [~] 9.2 Write property test for the compression round trip
    - **Property 8: Compression round trip**
    - **Validates: Requirements 6.1, 6.2, 6.3, 6.4, 6.5**
  - [~] 9.3 Write property test for archive header structure
    - **Property 9: Archive header structure**
    - **Validates: Requirements 6.10, 6.11**
  - [~] 9.4 Write property test for progress
    - **Property 10: Progress is monotonic**
    - **Validates: Requirements 6.7, 6.8**
  - [~] 9.5 Write property test for malformed archives
    - **Property 11: Malformed archives never terminate the process**
    - **Validates: Requirements 7.4, 7.5, 7.7**

- [ ] 10. Version and packaging tests
  - [~] 10.1 Write `tests/tst_version.cpp` fixture cases
    - Create temporary git repositories for a tagged commit, a commit after a tag, no tags, and only non-matching tags, and check the resolved version and fallback; skip when git is missing
    - Cover the no-git case with `CMAKE_DISABLE_FIND_PACKAGE_Git=ON` and check the configure status line
    - _Requirements: 1.4, 1.5, 1.6, 1.7, 1.8, 8.5_
  - [~] 10.2 Write property test for version parsing
    - Drive `frog_parse_git_describe` and `frog_format_version` through `cmake -P` with generated describe strings
    - **Property 1: Version parsing and formatting**
    - **Validates: Requirements 1.1, 1.2, 1.3**
  - [~] 10.3 Write `tests/tst_about.cpp`
    - Set an application version, construct `About` offscreen, and check the label text
    - _Requirements: 2.4_
  - [~] 10.4 Add smoke checks as a CTest case
    - Check that `about.ui` has no digit-based version text, that `FrogArchiver.pro` has no `VERSION` line, that the generated `version.h`, `config.xml`, and `packages.xml` contain the resolved version, and that the generated `version.h` is under the build directory
    - _Requirements: 2.1, 2.2, 2.5, 2.9, 2.10_

- [ ] 11. Update CI
  - [~] 11.1 Update `.github/workflows/main.yml`
    - Set `fetch-depth: 0` and `fetch-tags: true` on checkout
    - Configure with `-DFROG_BUILD_TESTS=ON`, run `ctest --test-dir build -C Release --output-on-failure` before packaging, and let a test failure fail the job
    - _Requirements: 8.1, 8.2, 8.3_
  - [~] 11.2 Update `.github/workflows/release.yml`
    - Set `fetch-depth: 0` and `fetch-tags: true` on checkout, run the tests, and add a step that checks the package file name contains the numeric part of the pushed tag
    - _Requirements: 8.1, 8.2, 8.3, 8.4_

- [~] 12. Final checkpoint
  - Run the full CTest suite locally, confirm CI passes on all three operating systems, and confirm a `v*` tag produces matching package versions
  - Ensure all tests pass, ask the user if questions arise.

## Task Dependency Graph

```json
{
  "waves": [
    { "id": 0, "tasks": ["1.1", "4.1"] },
    { "id": 1, "tasks": ["1.2", "3.1"] },
    { "id": 2, "tasks": ["2.1", "4.2", "4.3"] },
    { "id": 3, "tasks": ["2.2", "2.3", "4.4", "6.1"] },
    { "id": 4, "tasks": ["5", "6.2"] },
    { "id": 5, "tasks": ["7.1", "7.2", "7.3", "8.1", "8.2", "8.3", "8.4", "8.5", "9.1", "9.2", "9.3", "9.4", "9.5", "10.1", "10.2", "10.3", "10.4", "11.1", "11.2"] },
    { "id": 6, "tasks": ["12"] }
  ]
}
```
