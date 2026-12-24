# Composia WinUI 3

A C++23 look for [Composia](https://github.com/BehroozRezvani/Composia)'s lookless
controls. Composia handles input, layout and UI Automation. The library draws
with Direct2D and DirectWrite. It needs no XAML runtime or Windows App SDK.

Link after making `Composia::Controls` available from source or an installed
Composia 0.4 SDK. Use the same x64 clang-cl toolchain and runtime as Composia.

```cmake
add_subdirectory(vendor/Composia-WinUI3)
target_link_libraries(my_app PRIVATE Composia::WinUI3)
```

```cpp
#include <composia/WinUI3.hpp>

composia::winui3::Theme theme{app.appearance()};
theme.apply(*save, composia::winui3::ButtonStyle::accent);
```
