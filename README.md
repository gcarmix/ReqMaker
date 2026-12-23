# ReqMaker

Requirements management for system engineers, following **MIL-STD-498**. ReqMaker is an open source, portable desktop
application written in C++ with Qt 6: one executable for Linux or Windows, nothing to install, and one file per project.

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

## Use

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

`examples/uav-sample.rmp` is a small complete project to explore.

Settings (recent files, window layout) are kept in `reqmaker.ini` beside the executable. If that folder is read-only,
the user's configuration folder is used instead.

## Build

Requires CMake 3.21, a C++17 compiler and Qt 6.4 or later (Widgets; Test for the tests). There are no other
dependencies. On Debian or Ubuntu: `sudo apt install cmake g++ qt6-base-dev`.

    cmake -S . -B build
    cmake --build build --parallel
    ctest --test-dir build
    ./build/reqmaker examples/uav-sample.rmp

### Release executables

`scripts/build-release.sh` uses Docker to build one self-contained executable per platform, with Qt linked in:

- `dist/ReqMaker-<version>-linux-x86_64` runs on x86-64 distributions with glibc 2.35 or later (Ubuntu 22.04,
  Debian 12, Fedora 36) and a desktop using X11 or XWayland. Only basic desktop libraries of the system are used.
- `dist/ReqMaker-<version>-windows-x86_64.exe` runs on 64-bit Windows 10 (1809) or later.

The first run compiles Qt and takes several minutes; later runs reuse it.

## Project file

A project is a `.rmp` file: UTF-8 JSON that always starts with a header identifying it.

    {
        "header": {
            "format": "ReqMaker",
            "formatVersion": 2,
            "generator": "ReqMaker 1.1.0"
        },
        "components": [ ... ],

The other keys are `project`, `requirements`, `tests` and `counters`. A file without this header is refused, and so is one
written by a newer version of the format. Items refer
to each other by identifier, so files are readable and work well with version control. Files are validated when opened:
duplicate identifiers and circular links are rejected, and links to missing items are removed with a warning.

## Source layout

| Path | Content |
| --- | --- |
| `src/core/Project` | Data model, integrity rules, JSON |
| `src/core/Standard` | SSS/SRS outline and enumerations from MIL-STD-498 |
| `src/core/Trace` | Matrices and checks |
| `src/core/XlsxExport`, `DocxBuilder`, `SpecExport`, `ZipWriter` | Excel and Word output |
| `src/gui` | Main window, ribbon, theme and icons, pages and dialogs |
| `tests` | Core and user interface tests |
