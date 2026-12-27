# Install with vcpkg

The overlay provides `composia-winui3` and the Composia 0.4 revision it needs.
It builds Debug and Release libraries for Windows x64.

For an existing vcpkg app, replace the Composia 0.3 overlay or put this
overlay first. Update any explicit `find_package(Composia ...)` request to
`0.4`. Use the same installed SDK for the app and theme. If you already build
Composia with FetchContent or `add_subdirectory`, use the
[source instructions](../README.md#installation) instead.

The overlay builds the theme from its containing checkout. From your app's
directory, place that checkout under `vendor` and add the dependency to
`vcpkg.json`. Skip the clone if you already have a local checkout.

```powershell
git clone --depth 1 https://github.com/BehroozRezvani/Composia-WinUI3.git vendor/Composia-WinUI3
```

```json
{ "dependencies": ["composia-winui3"] }
```

In `CMakeLists.txt`, use the static runtime before creating the app target.

```cmake
cmake_minimum_required(VERSION 3.25)
project(my_app LANGUAGES CXX)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

find_package(ComposiaWinUI3 0.1 CONFIG REQUIRED)
add_executable(my_app WIN32 main.cpp ${COMPOSIA_MANIFEST})
target_link_libraries(my_app PRIVATE Composia::WinUI3)
```

Use an x64 Visual Studio developer PowerShell with `VCPKG_ROOT` set to your
vcpkg checkout.

```powershell
cmake -S . -B build -G "Ninja Multi-Config" -DCMAKE_CXX_COMPILER=clang-cl `
  "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" `
  "-DVCPKG_OVERLAY_PORTS=$PWD/vendor/Composia-WinUI3/ports" -DVCPKG_TARGET_TRIPLET=x64-windows-static
cmake --build build --config Release
```
