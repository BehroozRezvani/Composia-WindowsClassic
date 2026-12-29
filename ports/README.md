# Install with vcpkg

The overlay provides `composia-windowsclassic` and the Composia 0.4 revision it needs.
It builds Debug and Release libraries for Windows x64.

From your app directory, get the overlay for this release.

```powershell
git clone --depth 1 --branch v0.1.3 https://github.com/BehroozRezvani/Composia-WindowsClassic.git vendor/Composia-WindowsClassic
```

Put this overlay first if another one also provides Composia.
If you build Composia from source, use
the [source instructions](../README.md#installation) instead.

Add the theme to your app's `vcpkg.json` dependencies.

```json
{ "dependencies": ["composia-windowsclassic"] }
```

In `CMakeLists.txt`, use the static runtime before creating the app target.

```cmake
cmake_minimum_required(VERSION 3.25)
project(my_app LANGUAGES CXX)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

find_package(ComposiaWindowsClassic 0.1 CONFIG REQUIRED)
add_executable(my_app WIN32 main.cpp ${COMPOSIA_MANIFEST})
target_link_libraries(my_app PRIVATE Composia::WindowsClassic)
```

Use an x64 Visual Studio developer PowerShell with `VCPKG_ROOT` set to your
vcpkg checkout.

```powershell
cmake -S . -B build -G "Ninja Multi-Config" -DCMAKE_CXX_COMPILER=clang-cl `
  "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" `
  "-DVCPKG_OVERLAY_PORTS=$PWD/vendor/Composia-WindowsClassic/ports" -DVCPKG_TARGET_TRIPLET=x64-windows-static
cmake --build build --config Release
```

The overlay builds the theme from this checkout. For local development,
use `add_subdirectory` so source edits trigger a rebuild without a port version change.
