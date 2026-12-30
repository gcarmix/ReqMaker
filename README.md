<img src="resources/reqmaker.png" alt="" width="72" align="right">

# ReqMaker

Requirements management for system engineers, following **MIL-STD-498**. ReqMaker keeps requirements, trace links and
test results in one project file, and generates from it the system and software specifications (SSS, SRS) and the
Acceptance Test Report in Word, and the traceability matrices in Excel. It is a free and open source (GPLv3), portable
desktop application for Linux and Windows: one executable, nothing to install.

![Requirements page with the requirement table and the editor](docs/images/requirements.png)

[Download](#download) · [Features](#features) · [Getting started](#getting-started) · [Examples](#examples) ·
[Build from source](#build-from-source) · [Project file](#project-file) · [License](#license)

## Download

Get the executable for your platform from the [Releases](../../releases) page. Qt is linked in, so there is nothing else
to install.

| Platform | File | Needs |
| --- | --- | --- |
| Linux | `ReqMaker-1.0.0-linux-x86_64` | x86-64, glibc 2.35 or later (Ubuntu 22.04, Debian 12, Fedora 36), X11 or XWayland |
| Windows | `ReqMaker-1.0.0-windows-x86_64.exe` | 64-bit Windows 10 (1809) or later |

On Linux, make the file executable before starting it:

```sh
chmod +x ReqMaker-1.0.0-linux-x86_64
./ReqMaker-1.0.0-linux-x86_64
```

Settings (recent files, window layout) are kept in `reqmaker.ini` beside the executable. If that folder is read-only,
the user's configuration folder is used instead, as it always is for the macOS application.

## Features

- **Requirements** with type (the paragraphs of section 3 of the standard), verification method (demonstration, test,
  analysis, inspection, special), criticality, status, rationale and source.
- **Unique identifiers.** Each requirement and test gets an identifier such as `NAV-0007` that is unique in the
  project. Generated numbers are never reused, even after a deletion. Identifiers can be edited; links follow.
- **System structure**: a system divided into subsystems, HWCIs and CSCIs.
- **Traceability** between requirements of the system and its subsystems, and between requirements and tests.
  Circular links are not possible.
- **Traceability matrix and reverse traceability matrix**, as lists or as grids.
- **Undo and redo** for every change since the project was opened, up to 200 steps.
- **Verification records**: every execution of a test is recorded with result, date and time, who performed and
  witnessed it, the version tested and what was observed. The history is kept. A requirement is verified, with a date,
  when the latest result of every test linked to it is "Passed".
- **Acceptance Test Report (ATR)** in Word, generated from those records. MIL-STD-498 has no document of that name; the
  structure is based on its Software Test Report (DI-IPSC-81440), with an approval page added.
- **Checks**: missing text, "shall", verification method, trace link or test.
- **Excel export** (`.xlsx`): requirements, tests and all matrices.
- **SSS and SRS export** (`.docx`): documents structured according to DI-IPSC-81431 and DI-IPSC-81433.

## Screenshots

| Structure | Verification | Traceability |
| --- | --- | --- |
| [![Structure page: components as cards with the share of verified requirements](docs/images/structure.png)](docs/images/structure.png) | [![Verification page: tests with their recorded results](docs/images/verification.png)](docs/images/verification.png) | [![Traceability matrix from requirements to derived requirements and tests](docs/images/traceability.png)](docs/images/traceability.png) |

## Getting started

1. **File > New project** and give the system a short code; it becomes the prefix of its requirement identifiers.
2. On the **Structure** page, add subsystems and configuration items with **Add component**. Each card shows its number of
   requirements and the share verified by passed tests; its strip is green when all are verified and red when a test
   failed. The selected card is what the other pages show; click the background for the whole project.
3. Write requirements, and use **Trace to…** and **Link tests…** to trace them to higher-level requirements and to
   existing tests. **Add test** creates a new test already linked to the requirement.
4. Complete the narrative sections in the **Specification** page. Grey text is what is printed if you leave a section
   empty.
5. On the **Verification** page, record results with **Passed**, **Failed** or **Blocked**, and create the report with
   **Test report (ATR)**.
6. Export with the buttons of the **Export** tab. A CSCI gives an SRS; a system, subsystem or HWCI gives an SSS.

With "Include guidance in empty sections" selected, each empty section says what the standard asks for, so the
document can be completed in Word. When Word opens the document it asks to update its fields: answer *Yes* to fill in
the page numbers of the table of contents. In LibreOffice, use *Tools > Update > Indexes and Tables*.

## Examples

Two projects with fictional content are in [`examples`](examples). Open them with **File > Open**.

- [`water-purification-demo.rmp`](examples/water-purification-demo.rmp): a complete project with six
  components, 101 requirements and 34 tests. All sections of its SSS and SRS documents are written, and it has test
  results for the ATR, including failed and repeated tests.
- [`uav-sample.rmp`](examples/uav-sample.rmp): a small project with sections left open, to see the guidance that
  is printed in them.

## Build from source

Requires CMake 3.21, a C++17 compiler and Qt 6.4 or later (Widgets; Test for the tests). There are no other
dependencies. On Debian 12 or Ubuntu 24.04, or later:

```sh
sudo apt install cmake g++ qt6-base-dev
cmake -S . -B build
cmake --build build --parallel
ctest --test-dir build
./build/reqmaker examples/water-purification-demo.rmp
```

### macOS

ReqMaker for macOS is built from the same source. With [Homebrew](https://brew.sh):

```sh
xcode-select --install
brew install cmake qt
cmake -S . -B build -DCMAKE_PREFIX_PATH="$(brew --prefix qt)"
cmake --build build --parallel
ctest --test-dir build
open build/ReqMaker.app
```

That application needs the Qt of Homebrew. [`scripts/build-macos.sh`](scripts/build-macos.sh) uses Qt 6.4.3 from qt.io,
the last series for these systems, to make a disk image with a self-contained application for macOS 10.15 or later on
Intel and macOS 11 or later on Apple silicon. The [macOS workflow](.github/workflows/macos.yml) runs it on GitHub for
every push to `main` and keeps the disk image as an artifact of the run.

The application is not notarized by Apple, so macOS blocks a downloaded copy the first time. To allow it, open **System
Settings > Privacy & Security** and click **Open Anyway**. Before macOS 13, this is in **System Preferences > Security &
Privacy > General**.

### Linux and Windows executables

[`scripts/build-release.sh`](scripts/build-release.sh) uses Docker to build the self-contained executables listed under
[Download](#download) and writes them to `dist/`. Add `linux` or `windows` to build only one.

The first run compiles Qt and takes several minutes; later runs reuse it.

## Project file

A project is a `.rmp` file: UTF-8 JSON that always starts with a header identifying it.

```text
{
    "header": {
        "format": "ReqMaker",
        "formatVersion": 2,
        "generator": "ReqMaker 1.0.0"
    },
    "components": [ ... ],
    ...
}
```

The other keys are `project`, `requirements`, `tests` and `counters`. A file without this header is refused, and so is one
written by a newer version of the format. Items refer to each other by identifier, so files are readable and work well
with version control. Files are validated when opened: duplicate identifiers and circular links are rejected, and links to
missing items are removed with a warning.

## Source layout

| Path | Content |
| --- | --- |
| `src/core/Project` | Data model, integrity rules, JSON |
| `src/core/Standard` | SSS/SRS outline and enumerations from MIL-STD-498 |
| `src/core/Trace` | Matrices and checks |
| `src/core/XlsxExport`, `DocxBuilder`, `SpecExport`, `ZipWriter` | Excel and Word output |
| `src/gui` | Main window, ribbon, theme and icons, pages and dialogs |
| `tests` | Core and user interface tests |

## License

Copyright © 2026 Carmix.

ReqMaker is free software under the [GNU General Public License, version 3](LICENSE). You may use, study, change and
share it; if you distribute it, changed or not, you must do so under the same license and make the source code
available. It comes without any warranty. The projects and documents you create with ReqMaker are yours: the license does
not apply to them.

ReqMaker uses [Qt 6](https://www.qt.io), copyright The Qt Company Ltd. and other contributors, under the GNU Lesser
General Public License, version 3. The release executables contain an unmodified Qt 6.10.2 (6.4.3 for macOS) and the
[third-party components](https://doc.qt.io/qt-6/licenses-used-in-qt.html) it includes. Its source code is available from
download.qt.io ([6.10.2](https://download.qt.io/archive/qt/6.10/6.10.2/submodules/),
[6.4.3](https://download.qt.io/archive/qt/6.4/6.4.3/submodules/)), and the files in [`docker`](docker) and
[`scripts`](scripts) contain everything needed to rebuild the executables, also with a changed Qt.
