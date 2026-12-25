# Composia WinUI 3

A WinUI 3 theme for [Composia](https://github.com/BehroozRezvani/Composia).
It uses Direct2D and DirectWrite, with no XAML or Windows App SDK dependency.

## Installation

Use [Composia's Windows toolchain](https://github.com/BehroozRezvani/Composia#requirements).
CMake needs the `wil` and `cppwinrt` packages. Both are available through vcpkg.

Add this to `CMakeLists.txt` after `project()` and any existing Composia setup.
It tracks `main` for both libraries and reuses `Composia::Controls` if available.

```cmake
include(FetchContent)

if(NOT TARGET Composia::Controls)
    FetchContent_Declare(composia
        GIT_REPOSITORY https://github.com/BehroozRezvani/Composia.git
        GIT_TAG main
        GIT_SUBMODULES "")
    FetchContent_MakeAvailable(composia)
endif()

FetchContent_Declare(composia_winui3
    GIT_REPOSITORY https://github.com/BehroozRezvani/Composia-WinUI3.git
    GIT_TAG main)
FetchContent_MakeAvailable(composia_winui3)

add_executable(my_app WIN32 main.cpp ${COMPOSIA_MANIFEST})
target_link_libraries(my_app PRIVATE Composia::WinUI3)
```

For an existing app, keep your own `add_executable` call and link
`Composia::WinUI3` after it using your target name. Include `${COMPOSIA_MANIFEST}`
in the target's sources unless you supply an equivalent manifest.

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
