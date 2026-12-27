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
};
bool auto_hide_scrollbars() noexcept;

struct Reveal {
    float top{}, bottom{}; // Hidden DIPs from each edge of a hosted list.
    bool resetMarkers{};
};
// Repaint damages a part of the list, in its own DIPs. Without one, that goes through the parent of the list.
controls::List::RowRenderer rows(const controls::List&, const Theme&, bool framedDropdown = false,
                                 std::function<void(layout::Rect)> repaint = {}, std::shared_ptr<Reveal> = {});
}
