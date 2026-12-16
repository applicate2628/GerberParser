# G04 comment regression tests

Run from a Windows developer shell with the Windows SDK, CMake 3.20 or newer,
Ninja and an MSVC-compatible C++ compiler already available. Choose an output
path outside the checkout; these commands do not install dependencies.

```text
cmake -S tests -B <build-directory> -G Ninja -DCMAKE_CXX_COMPILER=clang-cl -DCMAKE_BUILD_TYPE=Debug
cmake --build <build-directory>
ctest --test-dir <build-directory> --output-on-failure
```

Use a separate build directory with `CMAKE_BUILD_TYPE=Release` for the optimized
configuration. The test executable calls the real `CGerberParser::Parse`.
Five cases preserve valid empty, ordinary, successive, multiline and long
comments. Four cases require the existing `const char*` error convention with
`Unterminated G04 comment` when the terminator is missing, including after a
valid comment. Each case runs in its own process with a ten-second timeout.
Assertion/error dialogs are disabled only in that test process.

The standalone target compiles the existing root library sources. A test-only
precompiled header supplies `<windows.h>` and `<string>` before legacy headers;
this avoids changing unrelated production include-order assumptions. It does
not repair or qualify the historical Visual Studio projects, which refer to
untracked `Composite.cpp` and `Composite.h` files.

This is a bounded regression for G04 truncation, not full Gerber grammar,
renderer, memory-ownership, sanitizer or platform qualification. No automated
workflow is added or required.

## Installed artwork consumer on Wave

Use the [existing port recipe and Windows toolchain](https://github.com/applicate2628/NablaPCB/blob/81e04e0c6bd7b227a2882dd6201b9debf641cebb/docs/qualification/RHI_GERBER_WAVE_20261215.md#build)
with this PR as the GerberParser source. The port globs the root C++ files.
Set `$dir` to the [DevKit Rev.D Gerbers directory](https://github.com/applicate2628/NablaPCB/tree/361bc88159cd3eee9fba4fe310280a946a2e54fd/docs/manufacturing-reference-fixtures/devkit-lipo-revd/HARDWARE/ESP32-DevKit-LiPo-Rev.D/Gerbers).
Run from an x64 developer shell, with this checkout in gp.

```powershell
clang-cl /EHsc /std:c++17 /I sdk/gp/include gp/tests/artwork.cpp sdk/gp/lib/gerberparser.lib /MD /Fe:artwork.exe
if ($LASTEXITCODE) { throw 'compile failed' }
$p = Join-Path $dir 'ESP32-DevKit-Lipo_Rev_D-'
$files = 'Edge_Cuts.gbr','F_Cu.gbr','B_Cu.gbr','PTH.drl','NPTH.drl' | ForEach-Object { $p + $_ }
.\artwork.exe @files
if ($LASTEXITCODE) { throw 'artwork regression' }
```

Wave, 2026-12-15. Before this change, CDrillsParser::Parse rejected PTH
with "Mode not supported" and NPTH with "Tool not defined". The legacy
render API remains unchanged. ReadDrillArtwork returns value objects using
CInputStream for unit and coordinate conversion. The installed consumer
exited 0 with 8 profile marks, 4085 top and 2356 bottom operations,
157 round PTH positions plus four straight slots and four NPTH positions.
Tests include diameter, signed endpoints, metric and inch units, tool reset,
invalid motion and truncated slots. Plating here is the fixture designation.
Only explicit decimal XY records and single straight G00/M15/G01/M16/G05
slots are covered. No project mapping or fabrication acceptance is implied.

## Four copper layers with X2 attributes

Use the same installed-consumer command. Rebuild consumers after installing the
new header and library together. Rectangle marks now carry a counterclockwise
angle in degrees. The check includes a 315° flash and refuses negative file
polarity, an undefined macro and a different exposure under the same macro name.

The [OLIMEX P4 Gerbers](https://github.com/applicate2628/NablaPCB/tree/3c6a09b6698d8e0005475c69d059e077d2ecaea9/docs/manufacturing-reference-fixtures/esp32-p4-pc-revd/HARDWARE/ESP32-P4-PC-Rev.D/Gerbers)
also ran through the [NablaPCB import test](https://github.com/applicate2628/NablaPCB/pull/137)
on Wave. The four copper images yielded 4,479, 1,058, 669 and 4,251 operations.
These inputs use positive polarity, one X2 record per line and a centred,
dark RotRect macro comprising one primitive 21. General macro expressions,
negative images and inference from proximity remain unsupported.

## Single X2 object net

Rebuild the library and all consumers together. The trailing UTF-8
`GerberMark::netName` changes the layout of the mark. The artwork test
exercises the lifetime of `TO.N` across drawing commands and tool switches,
targeted and global deletion, structured KiCad comments, escaped delimiters,
Unicode and malformed input. An empty name represents an absent, blank,
multiple or `N/C` label. A mark alone never connects a drill to a net.

On the four positive P4 copper images the importer retained 10,420 of 10,457
objects with a single label (4,470 / 1,048 / 656 / 4,246). Six marks carry
`N/C`, another 31 have no name. There are 302 distinct names. The product
tests exercise opt-in assignment and restoration of one trace with the
other 301 nets unchanged.
