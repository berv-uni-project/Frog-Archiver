# Frog Archiver

Desktop file compression tool using Huffman coding. C++ with Qt 6 Widgets, built with CMake.

## Layout

- `src/` application sources. Qt Widgets windows come as `.cpp`/`.h`/`.ui` triples: `mainwindow`, `compresswindow`, `extractwindow`, `about`, `license`.
- `src/huffmanencoding.*`, `src/huffmandecoding.*`, `src/huffmantree.h`, `src/prioqueue.h`: compression logic. Built as the static library `frogarchiver_core`, which depends only on Qt Core. Keep GUI code out of it.
- `src/i18n/`: translations. `src/FrogArchiver.qrc`: Qt resources. `assets/`: icons.
- `src/config/` and `src/packages/`: Qt Installer Framework templates (`*.in`).
- `cmake/Version.cmake`: resolves the version from git tags, falling back to `FROG_FALLBACK_VERSION` (1.0.0) in the root `CMakeLists.txt`.
- `tests/`: Qt Test plus RapidCheck property tests. `tests/support/generators.h` holds shared generators.
- `src/FrogArchiver.pro` and `src/FroqArchiver.rc` are legacy qmake files. CMake is the build of record.
- `.kiro/specs/version-info-and-unit-tests/`: spec for the version and test work.

## Build and test

```
cmake -S . -B build -DFROG_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

- Requires Qt 6 (Core, Gui, Widgets; Core and Test for tests). Point CMake at it with `CMAKE_PREFIX_PATH` if needed.
- `FROG_BUILD_TESTS` defaults to OFF. When ON, RapidCheck is fetched via FetchContent.
- Generated files (`version.h`, `config.xml`, `packages.xml`, Windows `.rc`) are written to `<build>/src/generated`. Do not commit them.
- CI is in `.github/workflows/main.yml` (build) and `release.yml` (packaging with CPack).

## Conventions

- Add a test by creating `tests/tst_<name>.cpp`. CMake globs `tst_*.cpp` and registers each as a CTest test run with `QT_QPA_PLATFORM=offscreen`. The glob uses `CONFIGURE_DEPENDS`, so a rebuild picks up new files.
- Property test iterations default to `max_success=100`. Override with the `RC_PARAMS` environment variable.
- Tests use C++17. The app target sets `CXX_STANDARD 11` as a plain variable, which has no effect, so check the real compiler flags before relying on newer features in `src/`.
- `aqtinstall.log` in the repo root is tracked in git but is a Qt installer log, not source. Leave it alone.
- The root `.gitignore` does not ignore `build/`, so keep build output out of commits.
