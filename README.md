[![Win](https://github.com/aiekick/EzLibs/actions/workflows/Win.yml/badge.svg)](https://github.com/aiekick/EzLibs/actions/workflows/Win.yml)
[![Linux](https://github.com/aiekick/EzLibs/actions/workflows/Linux.yml/badge.svg)](https://github.com/aiekick/EzLibs/actions/workflows/Linux.yml)
[![Code Coverage](https://github.com/aiekick/ezLibs/actions/workflows/Coverage.yml/badge.svg)](https://aiekick.github.io/ezlibs)
[![CodeFactor](https://www.codefactor.io/repository/github/aiekick/ezlibs/badge/master)](https://www.codefactor.io/repository/github/aiekick/ezlibs/overview/master)

# EzLibs

its my collection of Cpp11 cross platform self made "one header file only" libs

# dependencies 

No External libraries dependencies needed except Cpp11 standard library

Just the lib [EzGL](doc/EzGL.md) is depending of a Opengl Loader like [Glad](https://github.com/Dav1dde/glad/tree/c)

# HowTo 

you just need to include the libs in your project and use it. thats all.

Some libs are in inter dependencies, so you may need to include the EzLibs dir in your building system

# Available Libs :

|Lib|Doc|Tested|Status|Description|
|-|-|-|-|-|
|[ezAABB](doc/ezAABB.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|2D AABB Manipulation|
|[ezAABBCC](doc/ezAABBCC.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|3D AABBCC Manipulation|
|[ezActions](doc/ezActions.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|ezActions|
|[ezApp](doc/ezApp.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|App Manipulation, Current working dir|
|[ezArgs](doc/ezArgs.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|Command Options parsing|
|[ezBinBuf](doc/ezBinBuf.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|ezBinBuf|
|[ezBase64](doc/ezBase64.md)|:heavy_check_mark:|:heavy_check_mark:|:heavy_check_mark:|Base64 (RFC 4648) : bytes written padded, a text read back with or without its padding, refused when it is no base64|
|[ezBmp](doc/ezBmp.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|Bitmap WriterzBmp|
|[ezBuildInc](doc/ezBuildInc.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|ezBuildInc|
|[ezClass](doc/ezClass.md)|:construction:|:no_entry:|:construction:|ezClass|
|[ezCmdProc](doc/ezCmdProc.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|ezCmdProc|
|[ezCnt](doc/ezCnt.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|Spetials Containers|
|[ezCron](doc/ezCron.md)|:heavy_check_mark:|:heavy_check_mark:|:heavy_check_mark:|Crontab parsing and time execution|
|[ezCsv](doc/ezCsv.md)|:construction:|:no_entry:|:construction:|Csv manipulation|
|[ezCTest](doc/ezCTest.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|ezCTest|
|[ezDesktop](doc/ezDesktop.md)|:heavy_check_mark:|:heavy_check_mark:|:heavy_check_mark:|The launcher and the icon of an app on a freedesktop desktop (linux), put in the folder of the user|
|[ezDate](doc/ezDate.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|ezDate|
|[ezEmbed](doc/ezEmbed.md)|:construction:|:no_entry:|:construction:|ezEmbed|
|[ezExpr](doc/ezExpr.md)|:heavy_check_mark:|:heavy_check_mark:|:heavy_check_mark:|Math expression parsing and computing|
|[ezFdGraph](doc/ezFdGraph.md)|:construction:|:no_entry:|:construction:|ezFdGraph|
|[ezFigFont](doc/ezFigFont.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|ezFigFont|
|[ezFile](doc/ezFile.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|File Manipulation|
|[ezFmt](doc/ezFmt.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|ezFmt|
|[ezGraph](doc/ezGraph.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|Internal Node Graph System|
|[ezHwm](doc/ezHwm.md)|:heavy_check_mark:|:heavy_check_mark:|:heavy_check_mark:|The cpu and gpu use of the process : pdh on windows, the drm engine counters on linux, else nvml (the nvidia driver)|
|[ezImGui](doc/ezImGui.md)|:construction:|:no_entry:|:construction:|ezImGui|
|[ezIni](doc/ezIni.md)|:construction:|:no_entry:|:construction:|Ini File Reader/Writer|
|[ezJson](doc/ezJson.md)|:heavy_check_mark:|:heavy_check_mark:|:heavy_check_mark:|JSON value : any valid text read (a file too), written compact, the key order kept, members read with a default ; no exception|
|[ezLog](doc/ezLog.md)|:construction:|:construction:|:construction:|Log File Writer|
|[ezMat2](doc/ezMat2.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|Mat2 manipulation|
|[ezMat3](doc/ezMat3.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|Mat3 manipulation|
|[ezMat4](doc/ezMat4.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|Mat4 manipulation|
|[ezMath](doc/ezMath.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|Math methods|
|[ezMcp](doc/ezMcp.md)|:heavy_check_mark:|:heavy_check_mark:|:heavy_check_mark:|MCP server (Model Context Protocol) on 127.0.0.1 : tools an MCP client lists and calls, run on the app thread|
|[ezMesh](doc/ezMesh.md)|:heavy_check_mark:|:heavy_check_mark:|:heavy_check_mark:|Meshes of files (obj, ply, gltf, glb) as triangles of 9 floats a vertex, their smooth or flat normals made again, numbers read whatever the locale|
|[ezNamedPipe](doc/ezNamedPipe.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|ezNamedPipe|
|[ezNet](doc/ezNet.md)|:construction:|:no_entry:|:construction:|ezNet|
|[ezGL](doc/ezGL.md)|:construction:|:heavy_check_mark:|:construction:|Opengl manipulation|
|[ezGeo](doc/ezGeo.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|Geo manipulation|
|[ezOS](doc/ezOS.md)|:construction:|:no_entry:|:construction:|ezOS|
|[ezPlane](doc/ezPlane.md)|:construction:|:no_entry:|:construction:|3D Plane Manipulation|
|[ezPlugin](doc/ezPlugin.md)|:construction:|:no_entry:|:construction:|ezPlugin|
|[ezProfiler](doc/ezProfiler.md)|:heavy_check_mark:|:heavy_check_mark:|:heavy_check_mark:|Where the time goes, zone by zone, on every thread and on the gpu (OpenGL and its shared contexts, Vulkan and its queues) : frames, history, averages, given as plain data ; one test per zone while it is off|
|[ezProcess](doc/ezProcess.md)|:heavy_check_mark:|:heavy_check_mark:|:heavy_check_mark:|A program started with its input and its output in our hands, talked to line by line, without waiting (unix)|
|[ezQuadTree](doc/ezQuadTree.md)|:construction:|:no_entry:|:construction:|ezQuadTree|
|[ezQuat](doc/ezQuat.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|Quaternion Manipulation|
|[ezScreen](doc/ezScreen.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|ezScreen|
|[ezSerial](doc/ezSerial.md)|:construction:|:no_entry:|:construction:|ezSerial|
|[ezSha](doc/ezSha.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|ezSha|
|[ezSingleton](doc/ezSingleton.md)|:construction:|:no_entry:|:construction:|ezSingleton|
|[ezSqlite](doc/ezSqlite.md)|:construction:|:construction:|:construction:|ezSqlite|
|[ezStackString](doc/ezStackString.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|ezStackString|
|[ezStr](doc/ezStr.md)|:construction:|:no_entry:|:construction:|String Manipulation|
|[ezTemplater](doc/ezTemplater.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|ezTemplater|
|[ezTile](doc/ezTile.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|Geo Tile manipulation|
|[ezTime](doc/ezTime.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|Time manipulation|
|[ezTools](doc/ezTools.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|ezTools|
|[ezVariant](doc/ezVariant.md)|:construction:|:no_entry:|:construction:|Variant/Conversion for EzLIbs compatible types|
|[ezVdbWriter](doc/ezVdbWriter.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|OpenVdb partial file format writer|
|[ezVec2](doc/ezVec2.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|Vec2 Manipulation|
|[ezVec3](doc/ezVec3.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|Vec3 Manipulation|
|[ezVec4](doc/ezVec4.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|Vec4 Manipulation|
|[ezVoxWriter](doc/ezVoxWriter.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|Magicavoxel partial file format writer|
|[ezWorkerThread](doc/ezWorkerThread.md)|:construction:|:no_entry:|:construction:|ezWorkerThread|
|[ezXml](doc/ezXml.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|xml Parsing|
|[ezXmlConfig](doc/ezXmlConfig.md)|:construction:|:heavy_check_mark:|:heavy_check_mark:|xml config File Reader/Writer|

# Tests

The test suites are built when EzLibs is the top level project. On Linux, with the presets of `CMakePresets.json` :

```bash
cmake --preset linux-clang
cmake --build --preset linux-clang
ctest --test-dir build/linux-clang -C Debug --output-on-failure
```

`linux-gcc` works the same way. The OpenGL suites need a display : on a headless machine, run ctest under `xvfb-run -a`.

# Code Coverage

Linux only, with Clang (LLVM source based coverage). The whole pipeline is a single workflow preset :

```bash
xvfb-run -a cmake --workflow --preset linux-clang-coverage
```

The html report is then in `build/linux-clang-coverage/Tests/ezLibs/coverage_lcov/index.html`, restricted to the headers of `include/ezlibs`.

The workflow chains four presets, which can also be run one by one (from an IDE for instance) :

|Preset|Kind|What it does|
|-|-|-|
|`linux-clang-coverage`|configure|Clang, Debug, `USE_CODE_COVERAGE=ON`, in `build/linux-clang-coverage`|
|`linux-clang-coverage-prep`|build|builds the forceCover tool and preprocesses the headers with it|
|`linux-clang-coverage-build`|build|builds the instrumented test suites|
|`linux-clang-coverage-report`|build|runs the suites, merges the profiles, writes the lcov tracefile and the html report|

Notes :

- a red test is reported as a warning, it does not stop the report : what ran is still measured.
- without a display (`xvfb-run` or a real one), the OpenGL suites fail and EzGL is missing from the report.
- the outputs of `build/linux-clang-coverage/Tests/ezLibs/` : `lcov.info` (the tracefile), `report.txt` (llvm-cov report per executable), `coverage_utf8.txt` (annotated sources), `coverage_lcov/` (html), `coverage_bundle.tar.gz` (all of them).

Required tools : `clang`, `llvm` (`llvm-cov`, `llvm-profdata`, `llvm-config`), `libclang-dev` (forceCover links against libclang), GNU `make` (forceCover has its own Makefile), `lcov` (1.x or 2.x, `genhtml` included), `python3`, and `xvfb` for a headless machine. On Debian / Ubuntu :

```bash
sudo apt-get install clang llvm llvm-dev libclang-dev make lcov python3 xvfb \
                     libgl1-mesa-dev libx11-dev libxi-dev libxrandr-dev libxinerama-dev libxcursor-dev
```

The same pipeline runs in CI without presets (single config Debug build) : the GitHub [Coverage](.github/workflows/Coverage.yml) workflow publishes the html report on the [coverage pages](https://aiekick.github.io/ezlibs), and the Forgejo [SonarQube](.forgejo/workflows/sonar.yml) workflow sends `lcov.info` to sonar, and fails when the tracefile holds no record.

# License

Copyright :copyright: 2014-2024 Stephane Cuillerdier

See the [License file](LICENSE)
