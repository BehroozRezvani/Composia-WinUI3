#include "Drawing.hpp"
#include "Motion.hpp"
#include "Rows.hpp"
#include <winrt/Windows.UI.ViewManagement.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace composia::winui3 {
namespace detail {

bool auto_hide_scrollbars() noexcept {
    try { return winrt::Windows::UI::ViewManagement::UISettings{}.AutoHideScrollBars(); }
    catch (const winrt::hresult_error&) { return true; }
}

namespace {
struct Row {
    Label label, shortcut;
    controls::List::Index index;
    Transition marker;
};

// Keeps the drawing of a row to the part that an opening dropdown shows.
class RowClip final {
public:
    RowClip(ScopedSurfaceDraw& draw, const controls::List& list, const Reveal* reveal, std::size_t i, layout::Size size) {
        if (!reveal || (reveal->top <= 0 && reveal->bottom <= 0)) { return; }
        const float y = static_cast<float>(list.row_bounds(i).y - list.scroll_offset());
        const float top = std::max(0.f, reveal->top - y);
        const float bottom = std::min(size.height, list.bounds().height - reveal->bottom - y);
        hidden_ = top >= bottom;
        if (hidden_) { return; }
        dc_ = draw.context().get();
        dc_->PushAxisAlignedClip({0, top, size.width, bottom}, D2D1_ANTIALIAS_MODE_ALIASED);
    }
    ~RowClip() { if (dc_) { dc_->PopAxisAlignedClip(); } }
    RowClip(const RowClip&) = delete;
    RowClip& operator=(const RowClip&) = delete;
    [[nodiscard]] bool hidden() const { return hidden_; }

private:
    ID2D1DeviceContext* dc_{};
    bool hidden_{};
};

// The highlight and the focus ring of a row.
Rect row_box(layout::Size size, bool framedDropdown) {
    const float inset = framedDropdown ? DropdownMetrics::inset : RowMetrics::inset;
    return {inset, RowMetrics::gap, size.width - 2 * inset, size.height - 2 * RowMetrics::gap};
}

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

// The part of a row that its shortcut can take.
constexpr float shortcutShare = .45f;

// What the levels and the chevrons of a tree take before the text.
float indent(const controls::Items& items, std::size_t i) {
    return (items.level ? 16 * static_cast<float>(items.level(i)) : 0) + (items.level || items.expanded ? 20 : 0);
}

// Whether the rows make room for a check mark. A menu does so only while it shows one. Otherwise its labels
// would stand further from the edge than its shortcuts.
bool checks(const controls::Items& items, bool menu) {
    if (!items.checked || !menu) { return static_cast<bool>(items.checked); }
    for (std::size_t i = 0; i < items.count; ++i) {
        if (!(items.separator && items.separator(i)) && items.checked(i).value_or(false)) { return true; }
    }
    return false;
}
}

layout::Size measure_menu(const controls::List& list, float fontSize) {
    const auto& items = list.items();
    Label label;
    float text{};
    for (std::size_t i = 0; i < items.count; ++i) {
        if (items.separator && items.separator(i)) { continue; }
        float width = label.measure(items.label(i), fontSize).width;
        if (items.accelerator) {
            if (const auto key = items.accelerator(i); !key.empty()) {
                // WinUI leaves 24 DIPs between them.
                const float shortcut = label.measure(key, fontSize).width;
                width = std::max(width + 24 + shortcut, std::ceil(shortcut / shortcutShare));
            }
        }
        text = std::max(text, width + indent(items, i));
    }
    const float line = std::ceil(fontSize * 20 / 14);
    return {text + 2 * RowMetrics::margin + (checks(items, true) ? RowMetrics::checks : 0),
            fontSize > 14 ? line + 12 : line}; // As for a menu button. The app sets the usual height.
}

// The list owns this callback. Look up optional metadata in its current model after set_items.
// Bound the layout cache independently of the number of items in the model.
RowPainters rows(const controls::List& list, const Theme& theme, bool framedDropdown,
                 std::function<void(layout::Rect)> repaint, std::shared_ptr<Reveal> reveal) {
    // Suggestion lists and older popup controllers can reopen with identical
    // labels and no opening notification. Never carry a marker across queries.
    const bool animate = theme.animations() && (framedDropdown || repaint);
    // Controllers expose a read-only popup list. Damage it in its current
    // parent, which may change each time the popup opens.
    if (!repaint) {
        repaint = [&list](layout::Rect part) {
            if (auto* parent = list.parent()) {
                const auto place = list.bounds();
                parent->invalidate({place.x + part.x, place.y + part.y, part.width, part.height});
            }
        };
    }
    auto focus = [&list, framedDropdown, dark = theme.dark(), contrast = theme.high_contrast(), reveal]
        (ScopedSurfaceDraw& draw, std::size_t i, std::wstring_view, layout::Size size, State s, const StyleTokens& t) {
        if (!s.focusVisible) { return; }
        const RowClip clip{draw, list, reveal.get(), i, size};
        if (!clip.hidden()) { Paint{draw, t, s, dark, contrast}.focus(row_box(size, framedDropdown)); }
    };
    auto row = [&list, framedDropdown, dark = theme.dark(), contrast = theme.high_contrast(), cache = std::array<Row, 32>{},
                motion = Motion{animate}, repaint = std::move(repaint), reveal = std::move(reveal), column = std::optional<bool>{}]
        (ScopedSurfaceDraw& draw, std::size_t i, std::wstring_view text, layout::Size size, State s, const StyleTokens& t) mutable {
        if (reveal && reveal->resetMarkers) {
            for (auto& cached : cache) { cached.index.reset(); }
            reveal->resetMarkers = false;
        }
        const RowClip clip{draw, list, reveal.get(), i, size};
        if (clip.hidden()) { return; }
        const Paint p{draw, t, s, dark, contrast};
        auto& row = cache[i % cache.size()];
        const bool menu = list.role() == controls::ListRole::menu;
        const Rect r = row_box(size, framedDropdown);
        const float y = size.height / 2;
        const bool highlight = !s.disabled && (s.hovered || s.pressed || s.selected);
        if (highlight) {
            const bool tertiary = s.selected && !menu ? s.hovered && !s.pressed : s.pressed;
            const float alpha = tertiary ? (dark ? .042f : .024f) : (dark ? .061f : .037f);
            p.fill(r, t.radius, contrast ? p.brush(t.accent) : p.neutral(alpha));
        }
        if (!menu) {
            if (row.index != i || !row.label.matches(text)) {
                row.index = i;
                row.marker = {};
            }
            auto frame = motion.frame();
            const float target = s.selected ? std::clamp(r.height - 4, 0.f, s.pressed ? 10.f : 16.f) : 0;
            const float h = row.marker.to(frame, target);
            if (frame.moving) {
                motion.request([&list, repaint, edge = r.x + 4] {
                    const auto place = list.bounds();
                    repaint({0, 0, std::min(place.width, edge), place.height});
                });
            }
            const float x = r.x + (framedDropdown ? 1 : 0);
            const float top = framedDropdown ? std::round(y - h / 2) : y - h / 2;
            if (h > 0) {
                const auto ink = s.disabled ? p.text() : p.brush(contrast && highlight ? t.accentForeground : t.accent);
                p.fill({x, top, 3, h}, 1.5f, ink);
            }
        }
        const auto ink = p.text(contrast && highlight);
        const auto& items = list.items();
        const float margin = framedDropdown ? DropdownMetrics::label : RowMetrics::margin;
        float left = margin;
        left += indent(items, i);
        if (items.expanded) {
            if (auto open = items.expanded(i)) { chevron(p, left - 16, y, *open, ink); }
        }
        const bool marks = checks(items, menu);
        // Only the row that was chosen is painted again. The others have to make or give up room as well.
        if (std::exchange(column, marks).value_or(marks) != marks) {
            repaint({0, 0, list.bounds().width, list.bounds().height});
        }
        if (marks) {
            if (s.checked) {
                draw.context()->DrawLine({left, y}, {left + 4, y + 4}, ink, 1.5f);
                draw.context()->DrawLine({left + 3, y + 4}, {left + 11, y - 4}, ink, 1.5f);
            }
            left += RowMetrics::checks;
        }
        float right = size.width - margin;
        // The dropdown's text baseline sits one DIP above the centered line box.
        const float textHeight = size.height - (framedDropdown ? 2 : 0);
        if (items.accelerator) {
            const auto key = items.accelerator(i);
            if (!key.empty()) {
                const float width = std::max(0.f, (right - left) * shortcutShare);
                row.shortcut.paint(draw, key, t.fontSize, {right - width, 0, width, textHeight},
                                   contrast || s.disabled ? ink : p.neutral(dark ? .79f : .61f), DWRITE_TEXT_ALIGNMENT_TRAILING);
                right -= std::min(width, std::ceil(row.shortcut.width())) + RowMetrics::shortcutGap;
            }
        }
        row.label.paint(draw, text, t.fontSize, {left, 0, right - left, textHeight}, ink);
    };
    return {std::move(row), std::move(focus)};
}
}

namespace {
// Older 0.4 SDKs can only paint above children through the scrollbar.
void set_focus_renderer(auto& view, controls::Control::Renderer paint) {
    if constexpr (requires { view.set_overlay_renderer({}); }) {
        view.set_renderer({});
        view.set_overlay_renderer(std::move(paint));
    } else {
        view.set_renderer(std::move(paint));
    }
}
}

void Theme::apply(controls::ScrollView& view) const {
    view.set_tokens(tokens_);
    const auto focus = [list = dynamic_cast<const controls::List*>(&view)](const detail::Paint& p) {
        return p.state.focusVisible && (!list || !list->current());
    };
    set_focus_renderer(view, [&view, dark = dark_, contrast = contrast_, focus, outlined = false]
        (ScopedSurfaceDraw& draw, const controls::Control&, controls::State s, const controls::StyleTokens& t) mutable {
        const detail::Paint p{draw, t, s, dark, contrast};
        const bool show = focus(p);
        // A heading can become current without invalidating the rest of a list.
        if (outlined && !show) { view.invalidate(); }
        outlined = show;
        if (show && (!view.scrollbar() || view.scroll_limit() == 0)) { p.focus(detail::bounds(view)); }
    });
    view.set_scrollbar_renderer([&owner = view, dark = dark_, contrast = contrast_, focus,
                                 autoHide = detail::auto_hide_scrollbars(),
                                 motion = detail::Motion{animations_ && !contrast_},
                                 width = detail::Transition{}, opacity = detail::Transition{},
                                 offset = std::optional<double>{}, wasActive = false, lastActive = detail::Time{}]
        (ScopedSurfaceDraw& draw, const controls::ScrollView& view, const controls::ScrollView::Scrollbar& bar,
         const controls::StyleTokens& t) mutable {
        const detail::Paint p{draw, t, view.state(), dark, contrast};
        auto frame = motion.frame();
        const bool wide = bar.hovered || bar.dragging;
        const bool vertical = bar.track.height > bar.track.width;
        const bool active = wide || view.hovered();
        // Start the hold when the pointer leaves, even after a long idle hover.
        if (wasActive || (offset && *offset != view.scroll_offset())) { lastActive = frame.now; }
        wasActive = active;
        offset = view.scroll_offset();
        const float hold = 900 - detail::milliseconds(frame.now, lastActive);
        const float alpha = opacity.to(frame, !autoHide || active || hold > 0 || !frame.enabled ? 1.f : 0.f);
        const float expand = width.to(frame, wide ? 1.f : 0.f);
        const float thickness = 2 + 4 * expand;
        const auto resize = [&](layout::Rect r) {
            // Grow toward the content and leave the pointer target to ScrollView.
            if (vertical) { r.x += r.width - thickness; r.width = thickness; }
            else { r.y += r.height - thickness; r.height = thickness; }
            return r;
        };
        if (frame.moving || (autoHide && frame.enabled && !active && hold > 0)) {
            motion.request([&owner, vertical] {
                const auto b = owner.bounds();
                owner.invalidate(vertical ? layout::Rect{b.width - 9, 0, 9, b.height}
                                          : layout::Rect{0, b.height - 9, b.width, 9});
            }, frame.moving ? 16 : static_cast<int>(std::ceil(hold)));
        }
        // Paint the cue under the thumb so it still shows the scroll position.
        if (focus(p)) { p.focus(detail::bounds(view)); }
        if (alpha <= 0) { return; }
        if (expand > 0) {
            p.fill(resize(bar.track), thickness / 2, contrast ? p.brush(t.background) : p.neutral(.04f * alpha * expand));
        }
        const auto ink = contrast ? p.text() : p.state.disabled ? p.brush(t.disabled, alpha)
                                                              : p.neutral((bar.dragging ? .8f : .55f) * alpha);
        p.fill(resize(bar.thumb), thickness / 2, ink);
    });
}

void Theme::apply(controls::List& list) const {
    apply(static_cast<controls::ScrollView&>(list));
    detail::set_rows(list, detail::rows(list, *this, false, [&list](layout::Rect part) { list.invalidate(part); }));
    list.set_separator_renderer([dark = dark_, contrast = contrast_]
        (ScopedSurfaceDraw& draw, std::size_t, layout::Size size, const controls::StyleTokens& t) {
        const detail::Paint p{draw, t, {}, dark, contrast};
        p.fill({12, std::floor(size.height / 2), size.width - 24, 1}, 0, contrast ? p.text() : p.neutral(.09f));
    });
}

} // namespace composia::winui3
