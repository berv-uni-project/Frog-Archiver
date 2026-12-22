# Frog-Archiver

[![Codacy Badge](https://app.codacy.com/project/badge/Grade/9499202df20b4eabaf65e759823516b6)](https://www.codacy.com/gh/berv-uni-project/Frog-Archiver/dashboard?utm_source=github.com&amp;utm_medium=referral&amp;utm_content=berv-uni-project/Frog-Archiver&amp;utm_campaign=Badge_Grade)
[![FOSSA Status](https://app.fossa.com/api/projects/git%2Bgithub.com%2Fberv-uni-project%2FFrog-Archiver.svg?type=shield)](https://app.fossa.com/projects/git%2Bgithub.com%2Fberv-uni-project%2FFrog-Archiver?ref=badge_shield)


Frog Archiver is compression tools for any files you have.

## Frog Archiver v.1.0

### Build Status

| Github Action |
|:-------------:|
| ![CI](https://github.com/berv-uni-project/Frog-Archiver/workflows/CI/badge.svg) |

### Watch Demo Here

First (Alpha Version): [https://youtu.be/THsPWMalRmM](https://youtu.be/THsPWMalRmM)

Windows Version: [https://youtu.be/p-vew6fqxTY](https://youtu.be/p-vew6fqxTY)

Linux Version: [https://youtu.be/NKV_E7RWcxo](https://youtu.be/NKV_E7RWcxo)

### Screenshot

#### Linux

![Main Window](screenshot/linux/main-window.png)

![About](screenshot/linux/about.png)

![License](screenshot/linux/license.png)

![Compressing](screenshot/linux/compressing.png)

![Extract](screenshot/linux/extract.png)

#### Windows

![Main Window](screenshot/windows/main-window.png)

![About](screenshot/windows/about.png)

![License](screenshot/windows/license.png)

![Compressing](screenshot/windows/compressing.png)

![Extract](screenshot/windows/extract.png)

### How to Run

Download in Release Page.

### How to Build
Requirements: CMake 3.18+, a C++ compiler, Qt 6 (Core, Gui, Widgets) and git (the tests download RapidCheck at configure time).

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

If CMake cannot find Qt, pass `-DCMAKE_PREFIX_PATH=<path to Qt 6>`. Run the resulting `frogarchiver` binary from the `build` directory (on Windows and macOS it may be in a `src` or `Release` subfolder). To run it outside the build tree, bundle the Qt libraries with it (`windeployqt` or `macdeployqt`).

To create installable packages (`.zip`, `.tar.gz`, `.dmg`):

```sh
cmake --build build --config Release --target package
```

You can also open the root `CMakeLists.txt` in Qt Creator or another CMake-aware IDE.

### How to Develop
* Source code is in [src](/src/). Business logic without GUI dependencies is in the `frogarchiver_core` library, which the app and the tests share.
* Tests are in [tests](/tests/). Every `tests/tst_*.cpp` file is registered automatically. They use Qt Test and RapidCheck for property tests. Tests are off by default, so enable them:

```sh
cmake -S . -B build -DFROG_BUILD_TESTS=ON
cmake --build build --config Release
ctest --test-dir build --build-config Release --output-on-failure
```

* The version comes from git tags, with `1.0.0` as the fallback when no tag is available.
* API docs are generated with Doxygen (`doxygen Doxyfile`, output in `out/html`).
* CI builds, tests and packages on Linux, Windows and macOS for pushes and pull requests to `main`. See [CONTRIBUTING.md](CONTRIBUTING.md).### Created by :

* Adam Rotal Yuliandaru
* Ade Surya Ramadhani
* Bervianto Leo Pratama

---

Some source code modified from this source code : [Link](http://code.activestate.com/recipes/577480-huffman-data-compression/)


## License
[![FOSSA Status](https://app.fossa.io/api/projects/git%2Bgithub.com%2Fberv-uni-project%2FFrog-Archiver.svg?type=large)](https://app.fossa.io/projects/git%2Bgithub.com%2Fberv-uni-project%2FFrog-Archiver?ref=badge_large)
