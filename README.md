# Composia WinUI 3

A WinUI 3 theme for [Composia](https://github.com/BehroozRezvani/Composia).
It uses Direct2D and DirectWrite, with no XAML or Windows App SDK dependency.

## Installation

Add this after your Composia setup and `add_executable`. Replace `my_app`
with your target name.

```cmake
include(FetchContent)

FetchContent_Declare(ComposiaWinUI3
    GIT_REPOSITORY https://github.com/BehroozRezvani/Composia-WinUI3.git
    GIT_TAG v0.1.0)
FetchContent_MakeAvailable(ComposiaWinUI3)

target_link_libraries(my_app PRIVATE Composia::WinUI3)
```

The theme uses Composia 0.4. It reuses your `Composia::Controls` target or an
installed SDK and fetches a tested revision if neither is available.

<details>
<summary>Starting a new app</summary>

Use [Composia's Windows toolchain](https://github.com/BehroozRezvani/Composia#requirements).
Put these files next to your `main.cpp`.

`vcpkg.json`

```json
{ "dependencies": ["wil", "cppwinrt"] }
```

`CMakeLists.txt`

```cmake
cmake_minimum_required(VERSION 3.25)
project(my_app LANGUAGES CXX)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)
FetchContent_Declare(ComposiaWinUI3
    GIT_REPOSITORY https://github.com/BehroozRezvani/Composia-WinUI3.git
    GIT_TAG v0.1.0)
FetchContent_MakeAvailable(ComposiaWinUI3)

add_executable(my_app WIN32 main.cpp ${COMPOSIA_MANIFEST})
target_link_libraries(my_app PRIVATE Composia::WinUI3)
```

From an x64 Visual Studio developer PowerShell with `VCPKG_ROOT` set to your
vcpkg checkout, run

```powershell
cmake -S . -B build -G Ninja -DCMAKE_CXX_COMPILER=clang-cl -DCMAKE_BUILD_TYPE=Release `
  "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" `
  -DVCPKG_TARGET_TRIPLET=x64-windows-static
cmake --build build
```

</details>

[Install with vcpkg](ports/README.md)

## Usage

Apply the theme to your `composia::ElementWindow` before showing it.
Set individual styles afterwards.

```cpp
#include <composia/WinUI3.hpp>

namespace fluent = composia::winui3;

fluent::Theme theme{app.appearance()};
theme.apply(window);
theme.apply(*save, fluent::ButtonStyle::accent);
```

The [control gallery](gallery/main.cpp) shows how to follow Windows theme
changes while the app is running.

[MIT License](LICENSE)
