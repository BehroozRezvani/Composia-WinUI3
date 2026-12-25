# Composia WinUI 3

A C++23 look for [Composia](https://github.com/BehroozRezvani/Composia)'s lookless
controls. Composia handles input, layout and UI Automation. The library draws
with Direct2D and DirectWrite. It needs no XAML runtime or Windows App SDK.

## Add to an application

Use Composia 0.4 with controls enabled. The library still supports the
[development API at b56f03d](https://github.com/BehroozRezvani/Composia/tree/b56f03dd7ccebd82ff5a143362eb93348bfa178f).
The gallery uses the extended SDK with Text, Panel, Progress and editor placeholders.
With an earlier SDK set `-DCOMPOSIA_WINUI3_GALLERY=OFF`. Rebuild the library and
application against the same Composia checkout whenever its headers change.
Use the same x64 clang-cl toolchain and runtime as Composia.

If your application already provides `Composia::Controls`, put this project
in `vendor/Composia-WinUI3` and add two lines.

```cmake
add_subdirectory(vendor/Composia-WinUI3)
target_link_libraries(my_app PRIVATE Composia::WinUI3)
```

For installed libraries, use `find_package(ComposiaWinUI3 CONFIG REQUIRED)`
in place of `add_subdirectory`. It finds Composia and exports the same target.
Keep Composia's application manifest for per-monitor DPI awareness.

Once you have built the window's element tree, apply the theme before showing it.

```cpp
#include <composia/WinUI3.hpp>

namespace fluent = composia::winui3;

auto style = [&](const composia::Appearance& appearance) {
    fluent::Theme theme{appearance};
    theme.apply(window); // composia::ElementWindow
    theme.apply(*save, fluent::ButtonStyle::accent);
    theme.apply(*notifications, fluent::ToggleStyle::toggleSwitch);
};
style(app.appearance());
auto follow = app.on_appearance_changed(style);
```

The first call covers a whole window, including its background, title bar and
tooltips. The next two calls are optional overrides. Keep the connection for
as long as the window and referenced controls are alive. The theme itself can
go out of scope. Use the application's UI thread for all calls.
The theme follows `Appearance::animations`. Set it to `false` before constructing
the theme for a still rendering, or reapply on an animation preference change.

## Control coverage

| Composia type | Appearance |
| --- | --- |
| Button | Standard, accent or subtle |
| Text (extended SDK) | Body by default or `theme.apply(*heading, fluent::TextStyle::title)`. Wrapping and alignment stay with the application. |
| Toggle | Check box by default, or a switch with its name beside it |
| RadioGroup | A radio button for each option |
| Slider, Splitter | Horizontal and vertical, with hover and drag feedback |
| Progress (extended SDK) | Bar by default or `theme.apply(*progress, fluent::ProgressStyle::ring)` in a square slot. An unknown value shows moving segments or a rotating arc, or three stationary dots with motion off. |
| TextBox | Rich Edit text, selection and caret with a focus underline |
| ScrollView, List | Overlay scrollbar, selected rows, tree indents, checks, separators and shortcuts |
| Dropdown | Trigger and framed list aligned to the opening selection with the extended picker API |
| Menu | Trigger and popup list |
| ContextMenu, AutoSuggest | Popup colors and rows, applied directly to the controller |

Use `theme.apply_tree(*panel)` for one subtree or `theme.apply(*control)`
for one control. These calls replace the corresponding renderer and set local
tokens. Apply your variants, token overrides and custom renderers afterwards.
Style newly inserted controls when creating them, including controls returned
by `Items::content`. Apply the theme separately to each ContextMenu and
AutoSuggest controller. The [gallery](gallery/main.cpp) shows a complete application.
Move the slider to update both progress indicators. Select **Busy** to try the
indeterminate states and clear it to resume at the slider's current value.

Button, toggle and radio labels use the applied font to request enough room in
the extended SDK. Preferred sizes act as minimums. Reapply the theme after a
text scale change. For a custom font, supply a matching `set_label_measure`
callback. For a fixed-size custom renderer, clear the theme's measurement with
`control.set_label_measure({})` before setting the preferred size. Application
layout determines widths and heights. Allow room for localized
labels and larger Windows text sizes. TextBox resets its preferred size when
the font or padding changes. Set any custom size after applying the theme.
Row labels use the current model, so metadata queries such as `level` and
`accelerator` should be cheap and leave the model unchanged.

With `Picker::set_popup_presentation`, dropdowns open over the field when there is
room. A 120 DIP field with three default rows opens a 130 × 121 DIP popup. The
5 DIP frame surrounds the scroll area. Larger default rows and explicit
`Items::height` values are preserved. The default limit accommodates six rows.
Explicit height limits still apply. Restyling dismisses an open preview.
Detached popups use the Windows frame and shadow and request system acrylic.
Windows controls whether the material is visible. Hosted popups and contrast
themes use solid backgrounds. Older SDKs keep their original dropdown placement
and row sizes. Suggestions and dropdowns without the extended picker API
update selection markers immediately because the renderer cannot distinguish
two openings with identical labels.

## Build and test

Use an x64 Visual Studio developer shell with CMake 3.25 or later, Ninja and
[Composia's prerequisites](https://github.com/BehroozRezvani/Composia#requirements).
Set `CMAKE_PREFIX_PATH` to the installed Composia SDK and the directory providing
the WIL and C++/WinRT CMake packages, or supply the latter via your toolchain.

```powershell
cmake -S . -B out/build -G Ninja -DCMAKE_CXX_COMPILER=clang-cl -DCMAKE_BUILD_TYPE=Release `
    "-DCMAKE_PREFIX_PATH=C:/libs/composia;C:/libs/vcpkg/installed/x64-windows-static"
cmake --build out/build
ctest --test-dir out/build --output-on-failure
./out/build/winui3-gallery.exe
cmake --install out/build --prefix C:/libs/ComposiaWinUI3
```

The gallery, tests and install rules default to off when embedded. The
[consumer test](tests/consumer/CMakeLists.txt) exercises the installed package
or, with `-DWINUI3_SOURCE=<path>`, the subproject. Run the drawing tests in a
Windows desktop session. They read pixels from Composition surfaces with
the default device and WARP. In an isolated desktop session, run
`winui3-tests.exe --desktop` to exercise a detached dropdown during opening,
keyboard cancellation and changes to the motion preference. Configure with
`-DCOMPOSIA_WINUI3_DESKTOP_TESTS=ON` to include this in CTest on an isolated desktop.

## Motion

Switches slide and stretch, checkmarks draw in two strokes, and radio dots
and slider thumbs change size. Selection markers grow, shrink and compress
on press. Overlay scrollbars widen at the pointer and fade after use.
Progress indicators ease to a new value. With motion disabled, controls show
the destination immediately and scrollbars stay visible.

Dropdowns with the extended picker API reveal their contents from the initial
selection. The detached popup uses a Windows Composition clip. A hosted popup
reveals the theme's rows on its shared surface. Custom row children, separators
and scrollbars in a hosted popup appear immediately. Dismissal releases focus
and hides the popup immediately.

Control values, hit testing and automation remain synchronous. Direct2D renderers
sample elapsed time and request another repaint on the UI dispatcher only while
moving. A control outside the paint clip stops requesting frames. The default
durations follow [Windows motion timing](https://learn.microsoft.com/windows/apps/design/motion/timing-and-easing).
Snapshots capture the current frame. For a snapshot of the final appearance
immediately after a state change, apply a theme with animations disabled.

## Fidelity and scope

The visual reference is Microsoft's [WinUI common control templates](https://github.com/microsoft/microsoft-ui-xaml/tree/866683d67164cca7e65686a2268402f10cc0c5f4/controls/dev/CommonStyles)
and [Windows typography](https://learn.microsoft.com/windows/apps/design/signature-experiences/typography).
The renderers use DIPs, the Windows accent ramp, contrast colors and Segoe UI
Variable Text when available. Rich Edit uses Segoe UI.

This is an independent implementation. The tests cover selected pixels and
interactions. They do not establish pixel parity with every Windows App SDK
release. Focus rings fit inside Composia's clip. Menus, suggestions and hosted
popups use solid surfaces. Rich Edit uses uniform padding. Page transitions and
additional XAML template parts such as the TextBox clear button are outside this
implementation. Popup lists keep Composia's
default scrollbar and separator renderers where the controller only exposes
row and background styling.

Contributions follow Composia's [engineering principles](https://github.com/BehroozRezvani/Composia/blob/b56f03dd7ccebd82ff5a143362eb93348bfa178f/docs/engineering-principles.md)
and [contribution workflow](https://github.com/BehroozRezvani/Composia/blob/b56f03dd7ccebd82ff5a143362eb93348bfa178f/CONTRIBUTING.md).
Keep changes atomic and buildable, include focused tests and obtain independent
review before committing.

## License

Composia WinUI 3 is available under the [MIT License](LICENSE).
