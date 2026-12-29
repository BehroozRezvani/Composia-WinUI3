#include "Drawing.hpp"
#include "Motion.hpp"
#include "Rows.hpp"
#include <composia/Picker.hpp>
#include <dwmapi.h>
#include <winrt/Windows.System.h>
#include <algorithm>
#include <cmath>
#include <utility>

namespace composia::winui3 {
namespace {
using namespace detail;

constexpr float triggerInset = 44; // Text padding and the chevron.

// A dropdown shows its name as a placeholder only while it has no selection.
std::wstring_view trigger_text(const controls::Picker& picker, bool menu) {
    return menu || !picker.selected() ? picker.name() : picker.selected_text();
}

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

// SplitOpenThemeAnimation scales a clip around the middle of the trigger.
// Its initial radius is at least a quarter of the popup height.
// The two edges travel at the same speed until they reach the outer bounds.
struct Split {
    float height, center;
    float radius(float progress) const {
        const float offset = std::abs(center - height / 2);
        return std::lerp(std::max(height / 4, offset), height / 2 + offset, progress);
    }
};

Split opening_split(const controls::List& list, float height) {
    const auto i = list.current().value_or(0);
    if (i >= list.items().count) { return {height, height / 2}; }
    const auto row = list.row_bounds(i);
    const auto box = list.bounds();
    const auto top = static_cast<float>(row.y - list.scroll_offset());
    const float center = box.y + top + std::min(row.height, box.height) / 2;
    return {height, std::clamp(center, 0.f, height)};
}

Split window_split(const PopupWindow& window, layout::Rect trigger, const controls::List& list) {
    // The trigger keeps focus and can live in a child of the top-level owner.
    // Round its edges as Picker does before positioning the popup.
    auto owner = GetFocus();
    if (!owner || GetAncestor(owner, GA_ROOT) != window.owner_hwnd()) { owner = window.owner_hwnd(); }
    const float height = list.parent()->bounds().height;
    const float scale = GetDpiForWindow(owner) / 96.f;
    POINT origin{};
    RECT popup{};
    if (!scale || !ClientToScreen(owner, &origin) || !GetWindowRect(window.hwnd(), &popup)) {
        return opening_split(list, height);
    }
    const float center = (std::round(trigger.y * scale) + std::round((trigger.y + trigger.height) * scale)) / 2;
    // A monitor edge can move the opening item away from the trigger.
    return {height, std::clamp((origin.y - popup.top + center) / window.scale(), 0.f, height)};
}

// Each opening stays anchored to the field, even when the host has to
// move the popup away from the selected row to fit it in the viewport.
struct HostedOpening {
    Motion motion;
    Transition progress{0};
    std::optional<Split> split{};

    void update(const controls::Picker& picker, Reveal& hidden, Rect& r) {
        const auto& list = picker.popup();
        if (!split) {
            const auto field = picker.viewport_bounds(true);
            const auto frame = list.parent()->viewport_bounds();
            split = Split{r.height, std::clamp(field.y + field.height / 2 - frame.y, 0.f, r.height)};
            hidden.resetMarkers = true;
        }
        hidden.top = hidden.bottom = 0;
        // A row renderer can't clip separate children, separators or scrollbars.
        // Open those hosted lists in one paint rather than exposing an empty frame.
        if (list.items().content || list.items().separator || list.scroll_limit() > 0) {
            progress = Transition{1}; // Growing the host can remove the scrollbar.
            return;
        }
        auto animation = motion.frame();
        const float amount = progress.to(animation, 1, normal, Transition::Curve::decelerate);
        if (!animation.moving) { return; }
        const float radius = split->radius(amount);
        const float top = std::max(0.f, split->center - radius);
        const float bottom = std::min(r.height, split->center + radius);
        // Convert the same clip to list coordinates. The frame includes padding.
        const auto box = list.bounds();
        hidden.top = std::max(0.f, top - box.y);
        hidden.bottom = std::max(0.f, box.y + box.height - bottom);
        r.y = top;
        r.height = bottom - top;
        motion.request([&list] { if (auto* parent = list.parent()) { parent->invalidate(); } });
    }
};

bool material(auto& window, const StyleTokens& t, bool contrast, bool opening) {
    // DWM covers the full HWND, so keep it off until the split has finished.
    // Keep the canvas translucent throughout on systems with backdrop support.
    // An opaque clear would switch the rows to ClearType for just the opening.
    const auto backdrop = contrast || opening ? Window::Backdrop::none : Window::Backdrop::acrylic;
    const bool supported = window.set_backdrop(backdrop);
    bool translucent = false;
    if constexpr (requires { window.set_background(t.background, 1.f); }) {
        translucent = supported && !contrast;
        window.set_background(t.background, translucent ? .75f : 1.f);
    } else {
        window.set_background(t.background);
    }
    const COLORREF border = opening ? DWMWA_COLOR_NONE : RGB(t.border >> 16, t.border >> 8, t.border);
    (void)DwmSetWindowAttribute(window.hwnd(), DWMWA_BORDER_COLOR, &border, sizeof(border));
    const MARGINS margins{0, 0, 0, opening ? 0 : 1};
    (void)DwmExtendFrameIntoClientArea(window.hwnd(), &margins);
    return translucent;
}

struct Opening : Reveal {
    // A stale completion must never touch a closed, destroyed or reopened window.
    struct Presentation {
        PopupWindow* window;
        layout::Rect trigger;
        StyleTokens tokens;
        bool contrast;
        Connection closed, destroyed;
        composition::SpriteVisual fallback{nullptr};

        void add_fallback(const composition::InsetClip& clip) {
            // Keep the fallback behind the translucent rows and reveal both
            // through exactly the same split, including in the first frame.
            const auto& root = window->composition_target().root();
            const auto compositor = root.Compositor();
            const auto rgb = tokens.background;
            fallback = compositor.CreateSpriteVisual();
            fallback.RelativeSizeAdjustment({1, 1});
            fallback.Brush(compositor.CreateColorBrush({255, static_cast<std::uint8_t>(rgb >> 16),
                static_cast<std::uint8_t>(rgb >> 8), static_cast<std::uint8_t>(rgb)}));
            fallback.Clip(clip);
            root.Children().InsertAtBottom(fallback);
        }

        void finish() {
            if (!window) { return; }
            window->composition_target().canvas().Clip(nullptr);
            if (fallback) { fallback.Clip(nullptr); }
            if (!material(*window, tokens, contrast, false) || !fallback) { return; }

            // Only the backing layer fades. Text and selection stay fully opaque.
            const auto compositor = fallback.Compositor();
            const auto fade = compositor.CreateScalarKeyFrameAnimation();
            fade.InsertKeyFrame(0, 1);
            fade.InsertKeyFrame(1, 0, compositor.CreateCubicBezierEasingFunction({.5f, 0}, {0, .9f}));
            fade.Duration(std::chrono::milliseconds{fast});
            fallback.StartAnimation(L"Opacity", fade);
        }

        // Reopening from a close handler can replace this presentation
        // before the popup gets to our own close notification.
        ~Presentation() { cancel(); }

        void cancel() noexcept {
            window = nullptr;
            try {
                if (auto layer = std::exchange(fallback, nullptr)) {
                    if (auto parent = layer.Parent()) { parent.Children().Remove(layer); }
                }
            } catch (...) { LOG_CAUGHT_EXCEPTION(); }
        }
    };
    std::shared_ptr<Presentation> presentation;

    composition::InsetClip prepare(PopupWindow& window, layout::Rect trigger, StyleTokens t, bool contrast) {
        const auto& canvas = window.composition_target().canvas();
        const auto pending = canvas.Compositor().CreateInsetClip();
        canvas.Clip(pending);
        presentation = std::make_shared<Presentation>();
        presentation->window = &window;
        presentation->trigger = trigger;
        presentation->tokens = t;
        presentation->contrast = contrast;
        const auto weak = std::weak_ptr{presentation};
        const auto cancel = [weak](auto...) { if (auto p = weak.lock()) { p->cancel(); } };
        presentation->closed = window.on_closed(cancel);
        presentation->destroyed = window.on_destroy(cancel);
        if (material(window, t, contrast, true)) { presentation->add_fallback(pending); }
        return pending;
    }

    void start(const controls::List& list, const composition::InsetClip& clip) {
        if (!presentation->window) { return; }
        const auto compositor = clip.Compositor();
        const auto split = window_split(*presentation->window, presentation->trigger, list);
        const auto curve = compositor.CreateCubicBezierEasingFunction({0, 0}, {0, 1});
        const auto batch = compositor.CreateScopedBatch(composition::CompositionBatchTypes::Animation);
        const auto end = wil::scope_exit([&] {
            try { batch.End(); } catch (...) { LOG_CAUGHT_EXCEPTION(); }
        });
        const auto animate = [&](const wchar_t* edge, float distance) {
            const float from = distance - split.radius(0);
            if (from <= 0) { return; }
            const auto motion = compositor.CreateScalarKeyFrameAnimation();
            motion.InsertKeyFrame(0, from);
            motion.InsertKeyFrame(1, distance - split.radius(1), curve);
            motion.Duration(std::chrono::milliseconds{normal});
            clip.StartAnimation(edge, motion);
        };
        animate(L"TopInset", split.center);
        animate(L"BottomInset", split.height - split.center);
        const auto queue = winrt::Windows::System::DispatcherQueue::GetForCurrentThread();
        batch.Completed([weak = std::weak_ptr{presentation}, queue](const auto&, const auto&) noexcept {
            try {
                queue.TryEnqueue([weak]() noexcept {
                    try {
                        if (auto p = weak.lock()) { p->finish(); }
                    } catch (...) { LOG_CAUGHT_EXCEPTION(); }
                });
            } catch (...) { LOG_CAUGHT_EXCEPTION(); }
        });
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
    constexpr bool pads = DropdownMetrics::independent<Picker>;
    const bool dark = theme.dark(), contrast = theme.high_contrast();
    const bool framed = !menu && requires { typename Picker::PopupPresentation; };
    const bool hosted = framed || pads; // The popup draws the frame, outside the list.
    const auto reveal = framed && theme.animations() ? std::make_shared<Opening>() : nullptr;
    // Only the list painter can start the split on the first measured frame.
    // If an app replaces it, prepare the final material immediately.
    const auto pending = reveal ? std::make_shared<composition::InsetClip>(nullptr) : nullptr;
    picker.set_popup_renderer([hosted, dark, contrast, reveal, pending]
        (ScopedSurfaceDraw& draw, const controls::Control& list, State s, const StyleTokens& t) {
        if (pending && *pending) {
            reveal->start(static_cast<const controls::List&>(list), std::exchange(*pending, nullptr));
        }
        if (hosted || dynamic_cast<const controls::StyleScope*>(list.parent())) { return; }
        frame({draw, t, s, dark, contrast}, bounds(list));
    });
    set_rows(picker, rows(picker.popup(), theme, framed, {}, reveal));
    if constexpr (requires { typename Picker::PopupPresentation; }) {
        // Scale the 20 DIP body line while keeping vertical insets fixed.
        const float line = std::ceil(t.fontSize * 20 / 14);
        if (menu) {
            if constexpr (pads) {
                picker.set_popup_presentation({
                    .minimumRowHeight = t.fontSize > 14 ? line + 12 : 0.f,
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
        typename Picker::PopupPresentation style{
            .minimumRowHeight = std::max(DropdownMetrics::rowHeight, line + 17),
            .padding = DropdownMetrics::padding,
            .alignSelection = true,
            .paintHost = [t, dark, contrast, reveal, &picker,
                          opening = HostedOpening{Motion{theme.animations()}}]
                (ScopedSurfaceDraw& draw, layout::Size size) mutable {
                Rect clip{0, 0, size.width, size.height};
                if (reveal) { opening.update(picker, *reveal, clip); }
                auto* dc = draw.context().get();
                dc->PushAxisAlignedClip({0, clip.y, size.width, clip.y + clip.height}, D2D1_ANTIALIAS_MODE_ALIASED);
                const auto restore = wil::scope_exit([&] { dc->PopAxisAlignedClip(); });
                frame({draw, t, {}, dark, contrast}, {0, 0, size.width, size.height});
            },
            .prepareWindow = [t, contrast, reveal, &picker, painter = std::weak_ptr{pending}](auto& window) {
                auto& target = window.composition_target();
                target.set_background({0, 0, 0, 0});
                // Even with a custom list painter the theme owns the row markers.
                if (reveal) {
                    reveal->top = reveal->bottom = 0;
                    reveal->resetMarkers = true;
                }
                const auto clip = painter.lock();
                if (clip) { *clip = reveal->prepare(window, picker.viewport_bounds(true), t, contrast); }
                else {
                    target.canvas().Clip(nullptr);
                    material(window, t, contrast, false);
                }
            }
        };
        if constexpr (pads) { style.verticalPadding = DropdownMetrics::verticalPadding; }
        picker.set_popup_presentation(std::move(style));
    }
}
}

void Theme::apply(controls::Picker& picker) const {
    const bool menu = picker.popup().role() == controls::ListRole::menu;
    const auto palette = popup_tokens(*this);
    picker.set_tokens(palette);
    auto label = menu ? Label::attach(picker, palette.fontSize, triggerInset) : std::make_shared<Label>();
    if (!menu) {
        [](auto& field, const auto& label, float fontSize) {
            if constexpr (requires { field.set_label_measure({}); }) {
                // Selection changes repaint the field. Remeasure it too, for the lifetime of this look.
                auto changed = std::make_shared<Connection>(field.on_selection([&field](auto) {
                    field.invalidate_measure();
                }));
                field.set_label_measure([&field, label, changed, fontSize](std::wstring_view) {
                    const auto text = trigger_text(field, false);
                    const float width = text.empty() ? 0.f : label->measure(text, fontSize).width;
                    return layout::Size{std::max(64.f, width + triggerInset), std::ceil(fontSize * 20 / 14) + 12};
                });
            }
        }(picker, label, palette.fontSize);
    }
    picker.set_renderer([&picker, menu, dark = dark_, contrast = contrast_, label,
                         motion = Motion{animations_ && !menu}, hover = Transition{}, press = Transition{}]
        (ScopedSurfaceDraw& draw, const controls::Control& c, State s, const StyleTokens& t) mutable {
        const auto& trigger = static_cast<const controls::Picker&>(c);
        const auto r = bounds(c);
        s.pressed = s.pressed || trigger.expanded();
        const Paint p{draw, t, s, dark, contrast};
        p.button(r, ButtonStyle::standard);
        auto ink = contrast && !s.disabled && (s.hovered || s.pressed) ? p.accent() : p.text();
        label->paint(draw, trigger_text(trigger, menu), t.fontSize, {12, 0, r.width - triggerInset, r.height - 1}, ink);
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
    const auto palette = popup_tokens(*this);
    menu.set_tokens(palette);
    set_rows(menu, rows(menu.list(), *this));
    // Older 0.4 SDKs keep the size that the app gives.
    [](auto& target, float fontSize) {
        if constexpr (requires { target.set_measure({}); }) {
            target.set_measure([fontSize](const controls::List& list) { return measure_menu(list, fontSize); });
        }
    }(menu, palette.fontSize);
    pad_popup(menu);
}

void Theme::apply(controls::AutoSuggest& suggestions) const {
    suggestions.set_tokens(popup_tokens(*this));
    set_rows(suggestions, rows(suggestions.popup(), *this));
    pad_popup(suggestions);
}

} // namespace composia::winui3
