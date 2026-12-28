#pragma once

#include <composia/List.hpp>
#include <composia/Picker.hpp>
#include <composia/WinUI3.hpp>

namespace composia::winui3::detail {
// The frame wraps the same width as the closed field. Insets below start at the list edge.
struct DropdownMetrics {
    // Newer SDKs reserve vertical space independently of the popup width.
    // Earlier releases place five DIPs outside the list on all four sides.
    template<class Picker>
    static constexpr bool independent = requires(typename Picker::PopupPresentation p) { p.verticalPadding; };
    static constexpr float padding = independent<controls::Picker> ? 0.f : 5.f;
    static constexpr float verticalPadding = 5, rowHeight = 37;
    static constexpr float inset = 6 - padding, label = 18 - padding;
    static constexpr float frameRadius(float rowRadius) { return rowRadius + 4; }
};
// Highlights keep these from the edges of a row. A popup adds the difference above the first row and below the
// last, so that they are as far from its edges on all sides.
struct RowMetrics {
    static constexpr float inset = 4, gap = 2;
    static constexpr float popupPadding = inset - gap;
    static constexpr float margin = 16, checks = 24; // Beside the text, and what a check mark takes before it
    static constexpr float shortcutGap = 8;          // At the least
};
bool auto_hide_scrollbars() noexcept;

struct Reveal {
    float top{}, bottom{}; // Hidden DIPs from each edge of a hosted list.
    bool resetMarkers{};
};
// The focus ring is apart from the rest of a row, as it goes above the content that an app puts in the row.
struct RowPainters {
    controls::List::RowRenderer row, focus;
};
// The size of a menu row that shows each label and shortcut in full. Items::content is up to the app.
layout::Size measure_menu(const controls::List&, float fontSize);
// Repaint damages a part of the list, in its own DIPs. Without one, that goes through the parent of the list.
RowPainters rows(const controls::List&, const Theme&, bool framedDropdown = false,
                 std::function<void(layout::Rect)> repaint = {}, std::shared_ptr<Reveal> = {});
// Older 0.4 SDKs draw a row only behind its content.
void set_rows(auto& control, RowPainters painters) {
    if constexpr (requires { control.set_row_renderer(painters.row, painters.focus); }) {
        control.set_row_renderer(std::move(painters.row), std::move(painters.focus));
    } else {
        control.set_row_renderer([painters = std::move(painters)](auto&&... row) {
            painters.row(row...);
            painters.focus(row...);
        });
    }
}
}
