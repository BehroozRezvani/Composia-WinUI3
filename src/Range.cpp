#include "Drawing.hpp"
#include "Motion.hpp"
#include <composia/ElementAccessibility.hpp>
#include <algorithm>

namespace composia::winui3 {
namespace {
using namespace detail;

Rect along(bool vertical, float start, float center, float length, float thickness) {
    return vertical ? Rect{center - thickness / 2, start, thickness, length}
                    : Rect{start, center - thickness / 2, length, thickness};
}
}

void Theme::apply(controls::Slider& slider) const {
    slider.set_tokens(tokens_);
    slider.set_renderer([&slider, vertical = slider.axis() == layout::Axis::vertical, dark = dark_, contrast = contrast_,
                         motion = Motion{animations_}, inner = Transition{}]
        (ScopedSurfaceDraw& draw, const controls::Control& c, State s, const StyleTokens& t) mutable {
        const Paint p{draw, t, s, dark, contrast};
        const auto r = bounds(c);
        const auto& range = std::get<ElementAccessibility::RangeValue>(c.accessibility()->value);
        const double span = range.maximum - range.minimum;
        const float value = span > 0 ? static_cast<float>((range.value - range.minimum) / span) : 0;
        const float length = vertical ? r.height : r.width;
        const float center = (vertical ? r.width : r.height) / 2;
        // The pointer travels over the full control. Only constrain the thumb near an endpoint.
        const float radius = std::min({11.f, length / 2, center});
        const float at = std::clamp((vertical ? 1 - value : value) * length, radius, length - radius);
        const float thickness = contrast ? 2 : 4;
        p.fill(along(vertical, 0, center, length, thickness), 2, p.brush(s.disabled ? t.disabled : t.border));
        p.fill(along(vertical, vertical ? at : 0, center, vertical ? length - at : at, thickness), 2,
               p.accent());
        const auto thumb = along(vertical, at - radius, center, 2 * radius, 2 * radius);
        if (!contrast) { p.fill({thumb.x, thumb.y + 1, thumb.width, thumb.height}, radius, p.brush(0, .14f)); }
        p.fill(thumb, radius, p.brush(contrast ? t.background : dark ? 0x454545 : 0xffffff));
        p.outline(thumb, radius, contrast ? p.text() : p.brush(0, .06f));
        // WinUI's state transforms scale the same 12 DIP ellipse about its center.
        const float scale = s.disabled ? 1.167f : s.pressed ? .71f : s.hovered ? 1.167f : .86f;
        auto frame = motion.frame();
        const float size = std::min(radius * 2, 12 * inner.to(frame, scale, s.pressed ? normal : fast));
        p.fill(along(vertical, at - size / 2, center, size, size), size / 2, p.accent());
        if (frame.moving) { motion.request([&slider, thumb] { slider.invalidate(thumb); }); }
        p.focus(r);
    });
}

void Theme::apply(controls::Splitter& splitter) const {
    splitter.set_tokens(tokens_);
    splitter.set_renderer([vertical = splitter.axis() == layout::Axis::horizontal, dark = dark_, contrast = contrast_]
        (ScopedSurfaceDraw& draw, const controls::Control& c, State s, const StyleTokens& t) {
        const Paint p{draw, t, s, dark, contrast};
        const auto r = bounds(c);
        const bool active = !s.disabled && (s.hovered || s.pressed);
        const float center = (vertical ? r.width : r.height) / 2;
        const auto color = active ? p.accent() : contrast || s.disabled ? p.text() : p.neutral(.16f);
        p.fill(along(vertical, 0, center, vertical ? r.height : r.width, active ? 3 : 1), 1, color);
        p.focus(r);
    });
}

} // namespace composia::winui3
