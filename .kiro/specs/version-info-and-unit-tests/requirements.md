# Requirements Document

## Introduction

This spec covers two GitHub issues for Frog Archiver, a Qt6 and CMake desktop application that compresses files with Huffman coding.

- Issue #72, "Single point of truth Version Info". The version is currently written in several places that can drift apart: `project(... VERSION 1.0.0)` in the root `CMakeLists.txt`, `<Version>1.0.0</Version>` in `src/config/config.xml`, the hard-coded text "Version : 1.0" in `src/about.ui`, and `<Version>1</Version>` in `src/packages/org.berviantoleo.frogarchiver/packages.xml`. The Windows `.rc` file carries no version resource. The issue proposes deriving the version from a `v#.#.#` git tag at configure time and injecting it everywhere through CMake.
- Issue #45, "Unit Test". The project has no automated tests. The business logic (priority queue, Huffman tree, Huffman encoding and decoding) needs unit tests, and CI needs to run them.

Assumptions, open to change during review:

- Tests use Qt Test with CTest, because Qt6 is already a required dependency and no new package is needed.
- Release tags follow `v<MAJOR>.<MINOR>.<PATCH>`, for example `v1.2.0`.
- The root `project()` version stays as the fallback when git metadata is unavailable.
- Making the encoder and decoder testable may need small non-behavioral changes. Examples are replacing `exit(1)` with an error signal or return value, and separating file I/O from the algorithm. Those changes are in scope only to the extent the tests need them.

## Glossary

- **Frog_Archiver**: The Qt6 desktop application built from `src/`.
- **Build_System**: The CMake configuration, rooted at the top-level `CMakeLists.txt`, that configures, builds, tests, and packages Frog_Archiver.
- **Version_Resolver**: The CMake logic that determines the project version at configure time.
- **Version_Info**: The resolved version values, consisting of the numeric `MAJOR.MINOR.PATCH` and the user-facing version string.
- **Version_Header**: A header generated from a template by `configure_file` that exposes the user-facing version string to C++ code.
- **Version_Tag**: A git tag matching `v<MAJOR>.<MINOR>.<PATCH>`.
- **Fallback_Version**: The version declared in the root `project()` call, used when no Version_Tag can be resolved.
- **About_Dialog**: The `About` dialog of Frog_Archiver that shows application information.
- **Installer_Metadata**: The `config.xml` and `packages.xml` files used for Qt Installer Framework packaging.
- **Test_Suite**: The set of Qt Test executables registered with CTest.
- **Priority_Queue**: The `Queue<Type>` template in `prioqueue.h`.
- **Huffman_Tree**: The `Tree` class in `huffmantree.h`.
- **Huffman_Encoder**: The `HuffmanEncoding` class that compresses one or more files into an archive.
- **Huffman_Decoder**: The `HuffmanDecoding` class that extracts files from an archive.
- **Archive**: The binary output of Huffman_Encoder, which holds a file count followed by per-file name, frequency table, and bit-packed data.
- **CI_Pipeline**: The GitHub Actions workflows in `.github/workflows/`.

## Requirements

### Requirement 1: Resolve the version from git tags

**User Story:** As a maintainer, I want the version to be resolved from one source at configure time, so that I never edit version numbers by hand in several files.

#### Acceptance Criteria

1. WHEN the Build_System is configured inside a git repository that has a reachable Version_Tag, THE Version_Resolver SHALL derive the numeric MAJOR, MINOR, and PATCH values from the most recent reachable Version_Tag.
2. WHEN the current commit is not exactly at the most recent reachable Version_Tag, THE Version_Resolver SHALL append the commit count since that tag to the user-facing version string.
3. WHEN the current commit is exactly at the most recent reachable Version_Tag, THE Version_Resolver SHALL produce a user-facing version string equal to `MAJOR.MINOR.PATCH`.
4. IF the source directory is not a git repository, THEN THE Version_Resolver SHALL use the Fallback_Version.
5. IF the git executable is not found, THEN THE Version_Resolver SHALL use the Fallback_Version.
6. IF no Version_Tag is reachable from the current commit, THEN THE Version_Resolver SHALL use the Fallback_Version.
7. THE Version_Resolver SHALL ignore git tags that do not match the Version_Tag format.
8. THE Version_Resolver SHALL print the resolved user-facing version string as a configure-time status message.

### Requirement 2: Propagate the version everywhere

**User Story:** As a maintainer, I want every place that shows or embeds a version to use the resolved value, so that the About dialog, binaries, bundles, and packages always agree.

#### Acceptance Criteria

1. THE Build_System SHALL generate the Version_Header from a template using `configure_file`.
2. THE Build_System SHALL write the Version_Header into the build directory and not into the source tree.
3. WHEN Frog_Archiver starts, THE Frog_Archiver SHALL set the application version of the `QApplication` instance from the Version_Header.
4. WHEN the About_Dialog is displayed, THE About_Dialog SHALL show the version string from the Version_Header.
5. THE About_Dialog SHALL NOT contain a hard-coded version number.
6. WHEN Frog_Archiver is built for Windows, THE Build_System SHALL embed the Version_Info in the executable version resource.
7. WHEN Frog_Archiver is built for macOS, THE Build_System SHALL set the bundle version properties from the Version_Info.
8. WHEN the Build_System produces a package, THE Build_System SHALL set the CPack package version from the Version_Info.
9. WHEN the Build_System installs the Installer_Metadata, THE Build_System SHALL write the Version_Info into the installed `config.xml` and `packages.xml` files.
10. THE Build_System SHALL keep `src/FrogArchiver.pro` free of an independent version number.
11. IF the Version_Info changes between two configure runs, THEN THE Build_System SHALL regenerate the Version_Header with the new value.

### Requirement 3: Unit test infrastructure

**User Story:** As a developer, I want a unit test framework wired into CMake, so that I can run all tests with one command.

#### Acceptance Criteria

1. THE Build_System SHALL provide an option to enable building the Test_Suite.
2. WHERE building the Test_Suite is enabled, THE Build_System SHALL register each Qt Test executable with CTest.
3. WHERE building the Test_Suite is enabled, THE Build_System SHALL compile the business-logic sources into a library that both Frog_Archiver and the Test_Suite link against.
4. WHERE building the Test_Suite is enabled, THE Test_Suite SHALL run without displaying any GUI window.
5. WHEN the Test_Suite is run, THE Test_Suite SHALL exit with a non-zero status if any test case fails.
6. THE Test_Suite SHALL write temporary files only to a per-test temporary directory and SHALL remove them when the test finishes.

### Requirement 4: Priority queue tests

**User Story:** As a developer, I want tests for the priority queue, so that heap ordering and edge cases are protected from regressions.

#### Acceptance Criteria

1. WHEN items are pushed into the Priority_Queue and then popped until it is empty, THE Priority_Queue SHALL return the items in non-decreasing order of their comparison value.
2. WHEN an item is pushed into an empty Priority_Queue, THE Priority_Queue SHALL report it as not empty and return that item from `head`.
3. WHEN the last item is popped, THE Priority_Queue SHALL report it as empty.
4. WHEN more items are pushed than the initial capacity, THE Priority_Queue SHALL grow and retain every pushed item.
5. WHEN the Priority_Queue is constructed with a branching factor below 2, THE Priority_Queue SHALL behave as a queue with branching factor 2.
6. THE Priority_Queue SHALL return the same ordering for any branching factor of 2 or more.
7. WHEN `head` is called, THE Priority_Queue SHALL return the smallest item without removing it.

### Requirement 5: Huffman tree tests

**User Story:** As a developer, I want tests for the Huffman tree, so that code lookup and tree comparison are verified.

#### Acceptance Criteria

1. WHEN a Huffman_Tree is constructed, THE Huffman_Tree SHALL have a root with frequency 0 and no children.
2. WHEN a frequency and a character are set on a Huffman_Tree, THE Huffman_Tree SHALL return the same frequency and character from its getters.
3. WHEN two trees are compared with `==`, `!=`, `<`, `<=`, `>`, or `>=`, THE Huffman_Tree SHALL compare them by root frequency only.
4. WHEN two trees are combined under a new parent, THE Huffman_Tree SHALL return the code for each leaf character as a string of `0` and `1` where each `0` is a left step and each `1` is a right step.
5. WHEN a bit string that leads to a leaf is passed to `get_huf_char`, THE Huffman_Tree SHALL return true and the leaf character.
6. WHEN a bit string that leads to an internal node is passed to `get_huf_char`, THE Huffman_Tree SHALL return false.
7. WHEN `print_char` is called on a leaf holding a control character or a space, THE Huffman_Tree SHALL return a `/` followed by the three-digit octal code of the character.
8. WHEN `print_char` is called on a leaf holding a printable character other than space, THE Huffman_Tree SHALL return that character as a string.

### Requirement 6: Encoding and decoding tests

**User Story:** As a developer, I want tests for encoding and decoding, so that compression stays lossless.

#### Acceptance Criteria

1. WHEN a file is compressed by Huffman_Encoder and the Archive is extracted by Huffman_Decoder, THE Huffman_Decoder SHALL produce a file whose bytes equal the original file.
2. WHEN several files are compressed into one Archive and extracted, THE Huffman_Decoder SHALL produce every file with its original name and original bytes.
3. WHEN a file containing every byte value from 0 to 255 is compressed and extracted, THE Huffman_Decoder SHALL produce a file whose bytes equal the original file.
4. WHEN a file containing a single distinct byte value repeated many times is compressed and extracted, THE Huffman_Decoder SHALL produce a file whose bytes equal the original file.
5. WHEN a file of size 1 byte is compressed and extracted, THE Huffman_Decoder SHALL produce a file whose bytes equal the original file.
6. WHEN a file of repetitive text is compressed, THE Huffman_Encoder SHALL produce an Archive smaller than the original file.
7. WHEN compression completes, THE Huffman_Encoder SHALL emit `progressCounted` with the value 100 and emit `setEnabled` with the value true.
8. WHILE compression is running, THE Huffman_Encoder SHALL emit `progressCounted` values that do not decrease.
9. WHEN extraction completes, THE Huffman_Decoder SHALL emit `progressCounted` with the value 100 and emit `setEnabled` with the value true.
10. WHEN the Huffman_Encoder writes an Archive, THE Huffman_Encoder SHALL write the number of input files as the first byte.
11. WHEN the Huffman_Encoder writes a per-file header, THE Huffman_Encoder SHALL write the file name between two backslash characters followed by 256 frequency counts of 4 bytes each in big-endian order.

### Requirement 7: Error handling without process exit

**User Story:** As a user, I want invalid input to produce an error instead of a crash, so that a bad file does not close the application.

#### Acceptance Criteria

1. IF the Huffman_Encoder cannot open the output file, THEN THE Huffman_Encoder SHALL report an error through a signal and return without terminating the process.
2. IF the Huffman_Encoder cannot open an input file, THEN THE Huffman_Encoder SHALL report an error through a signal and return without terminating the process.
3. IF the Huffman_Encoder is given an empty input file, THEN THE Huffman_Encoder SHALL complete without terminating the process and without producing an invalid Archive.
4. IF the Huffman_Decoder cannot open the Archive file, THEN THE Huffman_Decoder SHALL report an error through a signal and return without terminating the process.
5. IF the Huffman_Decoder is given a truncated or malformed Archive, THEN THE Huffman_Decoder SHALL report an error through a signal and return without terminating the process.
6. IF `pop` or `head` is called on an empty Priority_Queue, THEN THE Priority_Queue SHALL report the error to the caller without terminating the process.
7. WHEN an error is reported by Huffman_Encoder or Huffman_Decoder, THE Frog_Archiver SHALL re-enable the user interface controls that were disabled for the operation.

### Requirement 8: CI integration

**User Story:** As a maintainer, I want CI to run the tests and check version output, so that regressions are caught before merge.

#### Acceptance Criteria

1. WHEN the CI_Pipeline runs on a push or pull request to `main`, THE CI_Pipeline SHALL configure the Build_System with the Test_Suite enabled and run CTest on each operating system in the build matrix.
2. IF any test in the Test_Suite fails, THEN THE CI_Pipeline SHALL mark the workflow run as failed.
3. WHEN the CI_Pipeline checks out the repository, THE CI_Pipeline SHALL fetch full history and tags so that the Version_Resolver can read Version_Tags.
4. WHEN the release workflow runs for a Version_Tag, THE Build_System SHALL produce packages whose version equals the numeric part of that tag.
5. THE Test_Suite SHALL include a test of the Version_Resolver output for a tagged commit, an untagged commit after a tag, and a repository without tags.
