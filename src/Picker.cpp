#include "Drawing.hpp"
#include "Motion.hpp"
#include "Rows.hpp"
#include <composia/Picker.hpp>
#include <dwmapi.h>
#include <algorithm>
#include <utility>

namespace composia::winui3 {
namespace {
using namespace detail;

StyleTokens popup_tokens(const Theme& theme) {
    auto t = theme.tokens();
    if (!theme.high_contrast()) {
        t.background = theme.dark() ? 0x2c2c2c : 0xf9f9f9;
        t.border = theme.dark() ? 0x414141 : 0xe5e5e5;
    }
    return t;
}

void frame(const Paint& p, Rect r) {
    const float radius = DropdownMetrics::frameRadius(p.t.radius);
    p.fill(r, radius, p.brush(p.t.background));
    p.outline(r, radius, p.brush(p.t.border));
}

Reveal opening_row(const controls::List& list) {
    const auto i = list.current().value_or(0);
    if (i >= list.items().count) { return {}; }
    const auto row = list.row_bounds(i);
    const auto top = static_cast<float>(row.y - list.scroll_offset());
    const float height = list.bounds().height;
    if (top >= height || top + row.height <= 0) { return {}; }
    return {std::max(0.f, top), std::max(0.f, height - top - row.height)};
}

// Each hosted opening gets its own copy of the frame painter. Keep the reveal
// anchored to the initial row while the user navigates or scrolls.
struct HostedOpening {
    Motion motion;
    Transition progress{0};
    std::optional<Reveal> start{};

    void update(const controls::List& list, Reveal& hidden) {
        if (!start) {
            start = opening_row(list);
            hidden.resetMarkers = true;
        }
        auto animation = motion.frame();
        const float remaining = 1 - progress.to(animation, 1);
        hidden.top = start->top * remaining;
        hidden.bottom = start->bottom * remaining;
        if (animation.moving) {
            motion.request([&list] { if (auto* parent = list.parent()) { parent->invalidate(); } });
        }
    }
};

struct Opening : Reveal {
    composition::InsetClip pending{nullptr};

    void prepare(const composition::SpriteVisual& canvas) {
        top = bottom = 0;
        resetMarkers = true;
        pending = canvas.Compositor().CreateInsetClip();
        canvas.Clip(pending);
    }

    void start(const controls::List& list) {
        // The first paint has the final measured rows and scroll offset. A retry
        // after device loss must not restart the compositor's animation.
        auto clip = std::exchange(pending, nullptr);
        const auto hidden = opening_row(list);
        const auto compositor = clip.Compositor();
        const auto curve = compositor.CreateCubicBezierEasingFunction({.2f, 0}, {0, 1});
        const auto animate = [&](const wchar_t* edge, float from) {
            if (from <= 0) { return; }
            const auto motion = compositor.CreateScalarKeyFrameAnimation();
            motion.InsertKeyFrame(0, from);
            motion.InsertKeyFrame(1, 0, curve);
            motion.Duration(std::chrono::milliseconds{fast});
            clip.StartAnimation(edge, motion);
        };
        animate(L"TopInset", hidden.top);
        animate(L"BottomInset", hidden.bottom);
    }
};

// Older SDKs have no space around the rows of a menu or of suggestions.
template<class Popup>
void pad_popup(Popup& popup) {
    if constexpr (requires { popup.set_vertical_padding(RowMetrics::popupPadding); }) {
        popup.set_vertical_padding(RowMetrics::popupPadding);
    }
}

// Older SDKs expose just the list renderer. Keep their in-list margins.
template<class Picker>
void popup_look(Picker& picker, const Theme& theme, StyleTokens t, bool menu) {
    constexpr bool pads = requires(typename Picker::PopupPresentation p) { p.verticalPadding; };
    const bool dark = theme.dark(), contrast = theme.high_contrast();
    const bool framed = !menu && requires { typename Picker::PopupPresentation; };
    const bool hosted = framed || pads; // The popup draws the frame, outside the list.
    const auto reveal = framed && theme.animations() ? std::make_shared<Opening>() : nullptr;
    picker.set_popup_renderer([hosted, dark, contrast, reveal]
        (ScopedSurfaceDraw& draw, const controls::Control& list, State s, const StyleTokens& t) {
        if (reveal && reveal->pending) { reveal->start(static_cast<const controls::List&>(list)); }
        if (hosted || dynamic_cast<const controls::StyleScope*>(list.parent())) { return; }
        frame({draw, t, s, dark, contrast}, bounds(list));
    });
    picker.set_row_renderer(rows(picker.popup(), theme, framed, {}, reveal));
    if constexpr (requires { typename Picker::PopupPresentation; }) {
        if (menu) {
            if constexpr (pads) {
                picker.set_popup_presentation({
                    .paintHost = [dark, contrast, &list = picker.popup()](ScopedSurfaceDraw& draw, layout::Size size) {
                        frame({draw, list.tokens(), {}, dark, contrast}, {0, 0, size.width, size.height});
                    },
                    .verticalPadding = RowMetrics::popupPadding
                });
            }
            return;
        }
        // Only the frame uses the window edge color. List separators keep their own stroke.
        if (!contrast) { t.border = dark ? 0x1b1b1b : 0xeaeaea; }
        picker.set_popup_presentation({
            .minimumRowHeight = DropdownMetrics::rowHeight,
            .padding = DropdownMetrics::padding,
            .alignSelection = true,
            .paintHost = [t, dark, contrast, reveal, &list = picker.popup(),
                          opening = HostedOpening{Motion{theme.animations()}}]
                (ScopedSurfaceDraw& draw, layout::Size size) mutable {
                Rect r{0, 0, size.width, size.height};
                if (reveal) {
                    opening.update(list, *reveal);
                    // The host also paints custom children, separators and scrollbars
                    // outside the row renderer. Keep a full backdrop under those.
                    if (!list.items().content && !list.items().separator && list.scroll_limit() == 0) {
                        r.y += reveal->top;
                        r.height -= reveal->top + reveal->bottom;
                    }
                }
                frame({draw, t, {}, dark, contrast}, r);
            },
            .prepareWindow = [t, contrast, reveal](auto& window) {
                const auto& canvas = window.composition_target().canvas();
                if (reveal) { reveal->prepare(canvas); }
                else { canvas.Clip(nullptr); }
                // Let DWM draw the rounded edge and shadow once. Keep the opaque fallback
                // on systems without a backdrop and in Windows contrast themes.
                const auto backdrop = contrast ? Window::Backdrop::none : Window::Backdrop::acrylic;
                const bool acrylic = window.set_backdrop(backdrop) && !contrast;
                if (acrylic) { window.set_background(t.background, .75f); }
                // The canvas clip also clips its clear. Keep a solid fill behind
                // the opening list on systems without a material behind it.
                winrt::Windows::UI::Color underlay{};
                if (!acrylic) {
                    underlay = {255, static_cast<std::uint8_t>(t.background >> 16),
                                static_cast<std::uint8_t>(t.background >> 8), static_cast<std::uint8_t>(t.background)};
                }
                window.composition_target().set_background(underlay);
                const COLORREF border = RGB(t.border >> 16, t.border >> 8, t.border);
                (void)DwmSetWindowAttribute(window.hwnd(), DWMWA_BORDER_COLOR, &border, sizeof(border));
            }
        });
    }
}
}

void Theme::apply(controls::Picker& picker) const {
    const bool menu = picker.popup().role() == controls::ListRole::menu;
    const auto palette = popup_tokens(*this);
    picker.set_tokens(palette);
    picker.set_renderer([&picker, menu, dark = dark_, contrast = contrast_, label = Label{},
                         motion = Motion{animations_ && !menu}, hover = Transition{}, press = Transition{}]
        (ScopedSurfaceDraw& draw, const controls::Control& c, State s, const StyleTokens& t) mutable {
        const auto& trigger = static_cast<const controls::Picker&>(c);
        const auto r = bounds(c);
        s.pressed = s.pressed || trigger.expanded();
        const Paint p{draw, t, s, dark, contrast};
        p.button(r, ButtonStyle::standard);
        auto ink = contrast && !s.disabled && (s.hovered || s.pressed) ? p.accent() : p.text();
        const auto text = menu || !trigger.selected() ? c.name() : trigger.selected_text();
        label.paint(draw, text, t.fontSize, {12, 0, r.width - 44, r.height - 1}, ink);
        auto animation = motion.frame();
        if (!s.hovered || s.disabled) { hover = Transition{0}; }
        const float entering = s.hovered && !s.disabled ? hover.to(animation, 1, normal) : 0;
        const float dip = 4 * entering * (1 - entering);
        const float push = press.to(animation, s.pressed ? 1.f : 0.f, s.pressed ? faster : fast);
        const float x = r.width - 17, y = r.height / 2 + push + dip;
        if (animation.moving) {
            motion.request([&picker] {
                const auto r = picker.bounds();
                picker.invalidate({r.width - 24, 0, 14, r.height});
            });
        }
        const auto arrow = menu || contrast || s.disabled ? ink : p.neutral(dark ? .79f : .61f);
        draw.context()->DrawLine({x - 5, y - 2}, {x, y + 3}, arrow, 1.3f);
        draw.context()->DrawLine({x, y + 3}, {x + 5, y - 2}, arrow, 1.3f);
        p.focus(r);
    });
    picker.set_popup_tokens(palette);
    popup_look(picker, *this, palette, menu);
}

void Theme::apply(controls::ContextMenu& menu) const {
    menu.set_tokens(popup_tokens(*this));
    menu.set_row_renderer(rows(menu.list(), *this));
    pad_popup(menu);
}

void Theme::apply(controls::AutoSuggest& suggestions) const {
    suggestions.set_tokens(popup_tokens(*this));
    suggestions.set_row_renderer(rows(suggestions.popup(), *this));
    pad_popup(suggestions);
}

} // namespace composia::winui3
