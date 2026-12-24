#include "Drawing.hpp"

namespace composia::winui3 {

void Theme::apply(controls::Button& button, ButtonStyle style) const {
    button.set_tokens(tokens_);
    auto label = detail::Label::attach(button, tokens_.fontSize, 24, DWRITE_TEXT_ALIGNMENT_CENTER);
    button.set_renderer([style, dark = dark_, contrast = contrast_, label]
        (ScopedSurfaceDraw& draw, const controls::Control& c, controls::State s, const controls::StyleTokens& t) mutable {
        detail::Paint p{draw, t, s, dark, contrast};
        const auto r = detail::bounds(c);
        p.button(r, style);
        const bool primary = style == ButtonStyle::accent;
        label->paint(draw, c.name(), t.fontSize, {12, 0, r.width - 24, r.height - 1},
                    contrast && !primary && !s.disabled && (s.hovered || s.pressed) ? p.accent() : p.text(primary),
                    DWRITE_TEXT_ALIGNMENT_CENTER);
        p.focus(r);
    });
}

} // namespace composia::winui3
