#include "Drawing.hpp"
#include "Rows.hpp"
#include <algorithm>
#include <array>
#include <cmath>

namespace composia::winui3 {
namespace detail {
namespace {
struct Row {
    Label label, shortcut;
};

void chevron(Paint p, float x, float y, bool expanded, Brush ink) {
    auto* dc = p.draw.context().get();
    if (expanded) {
        dc->DrawLine({x - 4, y - 2}, {x, y + 2}, ink, 1.3f);
        dc->DrawLine({x, y + 2}, {x + 4, y - 2}, ink, 1.3f);
    } else {
        dc->DrawLine({x - 2, y - 4}, {x + 2, y}, ink, 1.3f);
        dc->DrawLine({x + 2, y}, {x - 2, y + 4}, ink, 1.3f);
    }
}
}

// The list owns this callback. Look up optional metadata in its current model after set_items.
// Bound the layout cache independently of the number of items in the model.
controls::List::RowRenderer rows(const controls::List& list, const Theme& theme, bool framedDropdown) {
    return [&list, framedDropdown, dark = theme.dark(), contrast = theme.high_contrast(), cache = std::array<Row, 32>{}]
        (ScopedSurfaceDraw& draw, std::size_t i, std::wstring_view text, layout::Size size, State s, const StyleTokens& t) mutable {
        const Paint p{draw, t, s, dark, contrast};
        auto& row = cache[i % cache.size()];
        const bool menu = list.role() == controls::ListRole::menu;
        const float inset = framedDropdown ? DropdownMetrics::inset : 4;
        const Rect r{inset, 2, size.width - 2 * inset, size.height - 4};
        const float y = size.height / 2;
        const bool highlight = !s.disabled && (s.hovered || s.pressed || s.selected);
        if (highlight) {
            const bool tertiary = s.selected && !menu ? s.hovered && !s.pressed : s.pressed;
            const float alpha = tertiary ? (dark ? .042f : .024f) : (dark ? .061f : .037f);
            p.fill(r, t.radius, contrast ? p.brush(t.accent) : p.neutral(alpha));
        }
        if (s.selected && !menu) {
            const float h = std::clamp(r.height - 4, 0.f, s.pressed ? 10.f : 16.f);
            const float x = r.x + (framedDropdown ? 1 : 0);
            const float top = framedDropdown ? std::round(y - h / 2) : y - h / 2;
            p.fill({x, top, 3, h}, 1.5f, s.disabled ? p.text() : p.brush(contrast ? t.accentForeground : t.accent));
        }
        const auto ink = p.text(contrast && highlight);
        const auto& items = list.items();
        const float margin = framedDropdown ? DropdownMetrics::label : 16;
        float left = margin;
        if (items.level || items.expanded) {
            if (items.level) { left += 16 * static_cast<float>(items.level(i)); }
            if (items.expanded) {
                if (auto open = items.expanded(i)) { chevron(p, left + 4, y, *open, ink); }
            }
            left += 20;
        }
        if (items.checked) {
            if (s.checked) {
                draw.context()->DrawLine({left, y}, {left + 4, y + 4}, ink, 1.5f);
                draw.context()->DrawLine({left + 3, y + 4}, {left + 11, y - 4}, ink, 1.5f);
            }
            left += 24;
        }
        float right = size.width - margin;
        // The dropdown's text baseline sits one DIP above the centered line box.
        const float textHeight = size.height - (framedDropdown ? 2 : 0);
        if (items.accelerator) {
            const auto key = items.accelerator(i);
            if (!key.empty()) {
                const float width = std::max(0.f, (right - left) * .45f);
                row.shortcut.paint(draw, key, t.fontSize, {right - width, 0, width, textHeight},
                                   contrast || s.disabled ? ink : p.neutral(dark ? .79f : .61f), DWRITE_TEXT_ALIGNMENT_TRAILING);
                right -= std::min(width, std::ceil(row.shortcut.width())) + 8;
            }
        }
        row.label.paint(draw, text, t.fontSize, {left, 0, right - left, textHeight}, ink);
        p.focus(r);
    };
}
}

void Theme::apply(controls::ScrollView& view) const {
    view.set_tokens(tokens_);
    if (!dynamic_cast<controls::List*>(&view)) {
        view.set_renderer([dark = dark_, contrast = contrast_]
            (ScopedSurfaceDraw& draw, const controls::Control& c, controls::State s, const controls::StyleTokens& t) {
            detail::Paint{draw, t, s, dark, contrast}.focus(detail::bounds(c));
        });
    }
    view.set_scrollbar_renderer([dark = dark_, contrast = contrast_]
        (ScopedSurfaceDraw& draw, const controls::ScrollView& view, const controls::ScrollView::Scrollbar& bar,
         const controls::StyleTokens& t) {
        const detail::Paint p{draw, t, view.state(), dark, contrast};
        const float radius = std::min(bar.thumb.width, bar.thumb.height) / 2;
        if (bar.hovered || bar.dragging) {
            p.fill(bar.track, radius, contrast ? p.brush(t.background) : p.neutral(.04f));
        }
        p.fill(bar.thumb, radius, contrast || p.state.disabled ? p.text() : p.neutral(bar.dragging ? .8f : .55f));
    });
}

void Theme::apply(controls::List& list) const {
    apply(static_cast<controls::ScrollView&>(list));
    list.set_row_renderer(detail::rows(list, *this));
    list.set_separator_renderer([dark = dark_, contrast = contrast_]
        (ScopedSurfaceDraw& draw, std::size_t, layout::Size size, const controls::StyleTokens& t) {
        const detail::Paint p{draw, t, {}, dark, contrast};
        p.fill({12, std::floor(size.height / 2), size.width - 24, 1}, 0, contrast ? p.text() : p.neutral(.09f));
    });
}

} // namespace composia::winui3
