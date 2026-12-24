#include "Drawing.hpp"
#include "Rows.hpp"
#include <composia/Picker.hpp>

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
}

void Theme::apply(controls::Picker& picker) const {
    const bool menu = picker.popup().role() == controls::ListRole::menu;
    // A detached popup window takes its background from the trigger, including the corners.
    picker.set_tokens(popup_tokens(*this));
    picker.set_renderer([menu, dark = dark_, contrast = contrast_, label = Label{}]
        (ScopedSurfaceDraw& draw, const controls::Control& c, State s, const StyleTokens& t) mutable {
        const auto& trigger = static_cast<const controls::Picker&>(c);
        const auto r = bounds(c);
        s.pressed = s.pressed || trigger.expanded();
        const Paint p{draw, t, s, dark, contrast};
        p.button(r, ButtonStyle::standard);
        auto ink = contrast && !s.disabled && (s.hovered || s.pressed) ? p.accent() : p.text();
        const auto text = menu || !trigger.selected() ? c.name() : trigger.selected_text();
        label.paint(draw, text, t.fontSize, {12, 0, r.width - 44, r.height - 1}, ink);
        const float x = r.width - 17, y = r.height / 2 + (s.pressed ? 1 : 0);
        draw.context()->DrawLine({x - 5, y - 2}, {x, y + 3}, ink, 1.3f);
        draw.context()->DrawLine({x, y + 3}, {x + 5, y - 2}, ink, 1.3f);
        p.focus(r);
    });
    picker.set_popup_tokens(popup_tokens(*this));
    picker.set_popup_renderer([dark = dark_, contrast = contrast_]
        (ScopedSurfaceDraw& draw, const controls::Control& list, State s, const StyleTokens& t) {
        // A PopupWindow already has a solid canvas and a system frame. Only a hosted
        // layer needs its own rounded backdrop. PopupHost puts the list in a canvas.
        if (dynamic_cast<const controls::StyleScope*>(list.parent())) { return; }
        const Paint p{draw, t, s, dark, contrast};
        const auto r = bounds(list);
        p.fill(r, 8, p.brush(t.background));
        p.outline(r, 8, p.brush(t.border));
    });
    picker.set_row_renderer(rows(picker.popup(), *this));
}

void Theme::apply(controls::ContextMenu& menu) const {
    menu.set_tokens(popup_tokens(*this));
    menu.set_row_renderer(rows(menu.list(), *this));
}

void Theme::apply(controls::AutoSuggest& suggestions) const {
    suggestions.set_tokens(popup_tokens(*this));
    suggestions.set_row_renderer(rows(suggestions.popup(), *this));
}

} // namespace composia::winui3
