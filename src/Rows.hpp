#pragma once

#include <composia/List.hpp>
#include <composia/WinUI3.hpp>

namespace composia::winui3::detail {
// The frame wraps the same width as the closed field. Insets below start at the list edge.
struct DropdownMetrics {
    static constexpr float padding = 5, rowHeight = 37;
    static constexpr float inset = 1, label = 13;
    static constexpr float frameRadius(float rowRadius) { return rowRadius + 4; }
};
controls::List::RowRenderer rows(const controls::List&, const Theme&, bool framedDropdown = false,
                                 std::function<void()> repaint = {});
}
