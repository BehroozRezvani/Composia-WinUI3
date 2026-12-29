# Composia WinUI 3

A WinUI 3 theme for [Composia](https://github.com/BehroozRezvani/Composia).
It uses Direct2D and DirectWrite, with no XAML or Windows App SDK dependency.

## Installation

In an existing Composia app, add this after `add_executable`. Replace
`my_app` with your target name.

```cmake
include(FetchContent)

FetchContent_Declare(ComposiaWinUI3
    GIT_REPOSITORY https://github.com/BehroozRezvani/Composia-WinUI3.git
    GIT_TAG v0.1.4)
FetchContent_MakeAvailable(ComposiaWinUI3)

target_link_libraries(my_app PRIVATE Composia::WinUI3)
```

The theme requires Composia 0.4. CMake reuses your `Composia::Controls` target
or installed SDK and fetches a tested revision if neither is available.
If you use a prebuilt theme, rebuild it when you change the Composia SDK.

<details>
<summary>Starting a new app</summary>

Use [Composia's Windows toolchain](https://github.com/BehroozRezvani/Composia#requirements).
Save the [usage example](#usage) as `main.cpp` and put these files beside it.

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
    GIT_TAG v0.1.4)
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
./build/my_app.exe
```

</details>

[Install with vcpkg](ports/README.md)

## Usage

Apply the theme to the window first, then set individual control styles.
Keep the connection alive to follow Windows appearance changes.

```cpp
#include <composia/Application.hpp>
#include <composia/ElementWindow.hpp>
#include <composia/WinUI3.hpp>
#include <memory>

namespace look = composia::winui3;

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int show) {
    using namespace composia;
    Application app;
    auto sync = std::make_shared<controls::Toggle>(L"Automatic sync");
    auto panel = std::make_shared<Element>(ElementLayout{
        .kind = ElementLayout::Kind::stack, .padding = layout::Insets::all(20)});
    panel->add(sync);
    ElementWindow window(app, L"Settings", 320, 160, panel);

    auto style = [&](const Appearance& appearance) {
        look::Theme theme{appearance};
        theme.apply(window);
        theme.apply(*sync, look::ToggleStyle::toggleSwitch);
    };
    style(app.appearance());
    auto follow = app.on_appearance_changed(style);
    window.show(show);
    return app.run();
}
```

Use `theme.apply_tree(*panel)` for a subtree. Style controls added later,
context menus and suggestion controllers directly with `theme.apply`.
For a primary action, use `theme.apply(*save, look::ButtonStyle::accent)`.

Dropdowns measure the selected text or, when empty, the placeholder. Call
`set_preferred_size({})` to use the measured width with a minimum of 64 DIPs.
The popup shares the field's width. Set a wider preferred size if other
items need more room.

Set any preferred text box size after applying the theme. Give large menus
enough room for scaled text by increasing the maximum popup height.
A `ContextMenu` widens and heightens its rows for the text itself, from
the width and the row height that you give it. Leave room there for
elements that you put into the rows.

For focus cues above opaque content, use a Composia SDK with
`ScrollView::set_overlay_renderer` and, for the rows of a list, the second
argument of `List::set_row_renderer`. With older SDKs, leave the edges
clear when no scrollbar is visible, and the edges of rows as well.

Progress rings request at least 32 DIPs. To use a smaller ring, call
`set_label_measure({})` on the control after applying the theme.

## Gallery

With WIL and C++/WinRT on your CMake search path, run these commands
in an x64 Visual Studio developer shell from the theme checkout.

```powershell
cmake -S . -B out/build -G Ninja -DCMAKE_CXX_COMPILER=clang-cl -DCMAKE_BUILD_TYPE=Release
cmake --build out/build
ctest --test-dir out/build --output-on-failure
./out/build/winui3-gallery.exe
```

The [gallery](gallery/main.cpp) shows button variants, switches, dropdowns
and progress indicators. Run optional `COMPOSIA_WINUI3_DESKTOP_TESTS`
on an isolated desktop.

[MIT License](LICENSE)
