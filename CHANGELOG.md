# Changelog

## 0.1.5 - 2026-12-29

- Size dropdowns to the visible selection or placeholder, with a minimum width
  of 64 DIPs. Clearing the selection or replacing the items updates the width.
- Detect mismatched Composia headers when loading the installed CMake package.
- Use Composia `93e7dd8` for CMake and vcpkg. If you supply your own SDK,
  rebuild the theme and your app with the same revision.

## 0.1.4 - 2026-12-28

- Widen a `ContextMenu` and raise its rows as far as the text needs, also at a larger text size.
  This needs a Composia with `ContextMenu::set_measure`.
- Use Composia `4d83895` for CMake and vcpkg. If you provide your own SDK, update it to that revision,
  then rebuild the theme and your app. Composia's changelog has what changed for the keys of open
  dropdowns, lists and text fields, and for a slider at the end of a drag.

## 0.1.3 - 2026-12-28

- Keep the focus ring of the current row above opaque content in the row. This needs a Composia
  whose `set_row_renderer` takes a second renderer. A row renderer of your own replaces the ring too.
- Use Composia `5e661f0` for CMake and vcpkg. Dropdowns opened with a key show their focus ring at
  once. If you provide your own SDK, update it to that revision, then rebuild the theme and your app.

## 0.1.2 - 2026-12-27

- Keep the viewport focus ring above opaque content when the scrollbar
  is hidden or the content fits. Lists use this ring until a row is current.
- Use Composia `0f6d45e` for CMake and vcpkg. If you provide your own SDK,
  update it to a revision with `ScrollView::set_overlay_renderer`, then rebuild
  the theme and your app.

## 0.1.1 - 2026-12-27

Upgrade from 0.1.0 for fresh installs. Its pinned Composia revision is no longer available.

- Scale dropdown rows and triggers with Windows text size.
- Drag switches, cancel with Escape and keep focus clear of choice labels.
- Respect the system scrollbar setting and show keyboard focus over scrolling content.
  Apply custom list and scroll view renderers after the theme to keep them.
- Size progress rings and preserve formatting in disabled rich text.
- Style controls in child panes without changing the title bar.
- Build the WinUI 3 overlay from its checkout. Use Composia 21fb0ca for CMake
  and vcpkg so both support independent dropdown padding.
- Keep dropdown text smoothing stable during the transition to acrylic.
- Keep the window material and current selection when an app supplies a popup painter.
- Match the dropdown width to its field and leave five DIPs above and below
  the rows on Composia versions with separate vertical padding.
- Open dropdowns with the frame and rows together, using WinUI's 250 ms split.
  Hosted lists with scrolling, separators or custom content open immediately.
- Begin menu labels at the edge until a row is checked.
- Keep the highlight in menus and suggestions as far from the top and the bottom as from the sides.
  This needs a Composia with `verticalPadding`. Applying a theme to a button menu then closes it, as for a dropdown.
- Honor `FETCHCONTENT_SOURCE_DIR_COMPOSIA` before searching for an installed SDK.

## 0.1.0 - 2026-12-25

- Add a vcpkg overlay for `composia-winui3` and its Composia 0.4 dependency.
- Require the installed 0.4 SDK for prebuilt themes. Build both libraries from source otherwise.
- Reuse an existing Controls target or Composia 0.4 SDK and fetch Composia when needed.
- Follow the Windows animation preference through `Theme::animations()`.
- Animate switches, checkmarks, radio dots, slider thumbs, list selection,
  overlay scrollbars, dropdown chevrons and popup opening.
- Animate changes to determinate progress, sweep busy bars and rotate busy
  rings. Try both states with the gallery's Busy checkbox.

- Align dropdowns over the selected row and inset the highlight inside a rounded
  frame when Composia supports picker presentation. Request system acrylic for
  detached dropdowns outside contrast themes.

- Measure button, toggle and radio labels and style empty editor hints when supported by Composia.
- Draw one Progress control as a bar or ring and show a static busy cue for unknown values.
- Style retained body and title text. The gallery uses the extended SDK, including
  Panel backgrounds and a slider that drives both progress indicators.

- Add the Composia::WinUI3 library, light, dark and contrast themes and standard,
  accent and subtle button renderers.
- Draw Toggle as a check box or switch and show RadioGroup selection.
- Support horizontal and vertical Slider and Splitter controls.
- Style TextBox with a focus underline and native selection and caret.
- Style ScrollView, List, tree levels, check marks, accelerators and separators.
- Style Dropdown, Menu, ContextMenu and AutoSuggest rows.
- Add Theme::apply(window) and Theme::apply_tree for an existing control tree.
- Add a live gallery with system, light and dark theme selection.
- Include the MIT license in the repository and installed package.
