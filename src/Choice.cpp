#include "Drawing.hpp"
#include "Motion.hpp"
#include <algorithm>
#include <cmath>

namespace composia::winui3 {
namespace {
using namespace detail;
enum class Choice { box, track, radio };
constexpr float switchTravel = 20;

std::optional<float> preview(const auto& toggle) {
    if constexpr (requires { toggle.drag_position(); }) { return toggle.drag_position(); }
    return {};
}

Brush contrast_choice(const Paint& p, Choice kind, Rect box, float radius, std::uint32_t window) {
    const auto& t = p.t;
    const auto s = p.state;
    const bool hot = s.hovered || s.pressed;
    auto face = t.background;
    auto stroke = s.disabled ? t.disabled : t.foreground;
    auto ink = stroke;
    if (s.disabled) {
        face = window;
        if (kind == Choice::box && s.selected) {
            face = t.disabled;
            ink = window;
        }
    } else if (s.selected) {
        if (kind == Choice::box) {
            face = s.pressed ? t.background : hot ? t.foreground : t.accent;
            stroke = face;
            ink = s.pressed ? t.foreground : hot ? t.background : t.accentForeground;
        } else if (kind == Choice::radio) {
            face = hot ? t.background : t.accentForeground;
            ink = stroke = hot ? t.foreground : t.accent;
        } else if (!hot) {
            face = stroke = t.accent;
            ink = t.accentForeground;
        }
    } else if (hot) {
        face = kind == Choice::box && s.pressed ? t.accent : t.accentForeground;
        ink = stroke = t.accent;
    }
    p.fill(box, radius, p.brush(face));
    p.outline(box, radius, p.brush(stroke));
    return p.brush(ink);
}

void choice(controls::Control& control, const Theme& theme, Choice kind, std::uint32_t window) {
    const float left = kind == Choice::track ? 52 : 28;
    constexpr float right = 4; // Clear the inner focus stroke at the measured width.
    auto label = Label::attach(control, theme.tokens().fontSize, left + right);
    control.set_renderer([&control, kind, window, left, dark = theme.dark(), contrast = theme.high_contrast(), label,
                          motion = Motion{theme.animations()}, position = Transition{}, height = Transition{}, stretch = Transition{}]
        (ScopedSurfaceDraw& draw, const controls::Control& c, State s, const StyleTokens& t) mutable {
        const Paint p{draw, t, s, dark, contrast};
        const auto r = bounds(c);
        const bool track = kind == Choice::track;
        const float y = r.height / 2;
        const Rect box{0, y - 10, track ? 40.f : 20.f, 20};
        const float radius = kind == Choice::box ? t.radius : 10;
        Brush ink;
        if (contrast) {
            ink = contrast_choice(p, kind, box, radius, window);
        } else if (s.selected) {
            ink = p.text(true);
            p.fill(box, radius, p.accent());
        } else {
            ink = s.disabled ? p.text() : p.neutral(dark ? .79f : .61f);
            if (!s.disabled) {
                if (s.pressed || s.hovered) { p.fill(box, radius, p.neutral(s.pressed ? .09f : .06f)); }
                else { p.fill(box, radius, p.brush(dark ? 0 : 0xffffff, dark ? .1f : .4f)); }
            }
            auto stroke = s.disabled || (s.pressed && !track) ? p.neutral(dark ? .158f : .2169f) : p.brush(t.border);
            p.outline(box, radius, stroke);
        }
        auto frame = motion.frame();
        if (kind == Choice::box) {
            // Trace the short leg first, then continue up the longer leg.
            const float distance = 12 * position.to(frame, s.selected ? 1.f : 0.f);
            auto* dc = draw.context().get();
            if (distance > 0) {
                const float step = std::min(distance, 4.f);
                dc->DrawLine({4.5f, y}, {4.5f + step, y + step}, ink, 1.6f);
            }
            if (distance > 4) {
                dc->DrawLine({7.5f, y + 4}, {7.5f + distance - 4, y + 8 - distance}, ink, 1.6f);
            }
        } else if (track) {
            const bool pressed = s.pressed && !s.disabled;
            const auto drag = preview(static_cast<const controls::Toggle&>(c));
            if (drag) { position = Transition{*drag}; }
            const float travel = drag ? *drag : position.to(frame, s.selected ? 1.f : 0.f);
            const float size = height.to(frame, pressed || (s.hovered && !s.disabled) ? 14.f : 12.f, faster);
            const float extra = stretch.to(frame, pressed ? 3.f : 0.f, faster);
            const float width = size + extra;
            const float x = std::lerp(10 + extra / 2, 10 + switchTravel - extra / 2, travel);
            p.fill({x - width / 2, y - size / 2, width, size}, 7, ink);
        } else {
            const float target = !s.selected ? 0 : s.disabled ? 14 : s.pressed ? 10 : s.hovered ? 14 : 12;
            const float size = height.to(frame, target, s.pressed ? fast : normal);
            p.fill({10 - size / 2, y - size / 2, size, size}, 7, ink);
        }
        if (frame.moving) {
            motion.request([&control, left] { control.invalidate({0, 0, left, control.bounds().height}); });
        }
        label->paint(draw, c.name(), t.fontSize, {left, 0, r.width - left - right, r.height}, p.text());
        p.focus(r);
    });
}
}

void Theme::apply(controls::Toggle& toggle, ToggleStyle style) const {
    toggle.set_tokens(tokens_);
    const bool track = style == ToggleStyle::toggleSwitch;
    [](auto& control, float travel) {
        if constexpr (requires { control.set_drag_travel(travel); }) { control.set_drag_travel(travel); }
    }(toggle, track ? switchTravel : 0.f);
    choice(toggle, *this, track ? Choice::track : Choice::box, window_);
}

void Theme::apply(controls::RadioGroup& group) const {
    group.set_tokens(tokens_);
    for (std::size_t i = 0; i < group.children().size(); ++i) {
        choice(group.option(i), *this, Choice::radio, window_);
    }
}

} // namespace composia::winui3
