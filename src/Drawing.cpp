#include "Drawing.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace composia::winui3::detail {
namespace {
const wchar_t* family(IDWriteFactory* factory) {
    wil::com_ptr<IDWriteFontCollection> fonts;
    THROW_IF_FAILED(factory->GetSystemFontCollection(fonts.put()));
    UINT32 index;
    BOOL found;
    THROW_IF_FAILED(fonts->FindFamilyName(L"Segoe UI Variable Text", &index, &found));
    return found ? L"Segoe UI Variable Text" : L"Segoe UI";
}

D2D1_ROUNDED_RECT rounded(Rect r, float radius, float inset = 0) {
    radius = std::max(0.f, std::min({radius, r.width / 2, r.height / 2}) - inset);
    return {{r.x + inset, r.y + inset, r.x + r.width - inset, r.y + r.height - inset}, radius, radius};
}
}

void Label::prepare(IDWriteFactory7* factory, std::wstring_view text, float fontSize, DWRITE_TEXT_ALIGNMENT alignment) {
    if (!layout_ || text_ != text || size_ != fontSize) {
        TextLayout next(factory, text, fontSize, DWRITE_FONT_WEIGHT_NORMAL, family(factory));
        auto* layout = next.layout().get();
        THROW_IF_FAILED(layout->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP));
        THROW_IF_FAILED(layout->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER));
        THROW_IF_FAILED(layout->SetTextAlignment(alignment));
        wil::com_ptr<IDWriteInlineObject> ellipsis;
        THROW_IF_FAILED(factory->CreateEllipsisTrimmingSign(layout, ellipsis.put()));
        const DWRITE_TRIMMING trimming{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
        THROW_IF_FAILED(layout->SetTrimming(&trimming, ellipsis.get()));
        text_ = text;
        size_ = fontSize;
        layout_ = std::move(next);
    }
}

layout::Size Label::measure(std::wstring_view text, float fontSize, DWRITE_TEXT_ALIGNMENT alignment) {
    if (!layout_ || text_ != text || size_ != fontSize) {
        wil::com_ptr<IDWriteFactory7> factory;
        THROW_IF_FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory7),
            reinterpret_cast<IUnknown**>(factory.put())));
        prepare(factory.get(), text, fontSize, alignment);
    }
    // Measure from the origin. Centering in an unbounded slot rounds away
    // fractional advances and can trim the last glyph at the requested width.
    auto* layout = layout_->layout().get();
    THROW_IF_FAILED(layout->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING));
    THROW_IF_FAILED(layout->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR));
    constexpr float limit = std::numeric_limits<float>::max();
    layout_->resize(limit, limit);
    const auto m = layout_->metrics();
    return {std::ceil(m.widthIncludingTrailingWhitespace), std::ceil(m.height)};
}

std::shared_ptr<Label> Label::attach(controls::Control& control, float fontSize, float inset,
                                     DWRITE_TEXT_ALIGNMENT alignment) {
    auto label = std::make_shared<Label>();
    // Older 0.4 checkouts support painting only.
    [](auto& target, auto measure) {
        if constexpr (requires { target.set_label_measure(measure); }) {
            target.set_label_measure(std::move(measure));
        }
    }(control, [label, fontSize, inset, alignment](std::wstring_view text) {
        if (text.empty()) { return layout::Size{inset, std::max(32.f, std::ceil(fontSize * 20 / 14) + 12)}; }
        const auto size = label->measure(text, fontSize, alignment);
        return layout::Size{size.width + inset, size.height + 12};
    });
    return label;
}

void Label::paint(ScopedSurfaceDraw& draw, std::wstring_view text, float fontSize, Rect r, Brush ink,
                  DWRITE_TEXT_ALIGNMENT alignment) {
    if (text.empty() || r.width <= 0 || r.height <= 0) { return; }
    prepare(draw.text_factory().get(), text, fontSize, alignment);
    auto* layout = layout_->layout().get();
    if (layout->GetTextAlignment() != alignment) { THROW_IF_FAILED(layout->SetTextAlignment(alignment)); }
    if (layout->GetParagraphAlignment() != DWRITE_PARAGRAPH_ALIGNMENT_CENTER) {
        THROW_IF_FAILED(layout->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER));
    }
    layout_->resize(r.width, r.height);
    auto* dc = draw.context().get();
    dc->PushAxisAlignedClip({r.x, r.y, r.x + r.width, r.y + r.height}, D2D1_ANTIALIAS_MODE_ALIASED);
    dc->DrawTextLayout({r.x, r.y}, layout_->layout().get(), ink, D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
    dc->PopAxisAlignedClip();
}

Brush Paint::text(bool onAccent) const {
    if (state.disabled) {
        if (onAccent && !contrast) { return brush(0xffffff, dark ? .53f : 1.f); }
        return brush(t.disabled);
    }
    if (contrast) { return brush(onAccent ? t.accentForeground : t.foreground); }
    if (onAccent) { return brush(t.accentForeground, state.pressed ? (dark ? .5f : .7f) : 1.f); }
    return state.pressed ? neutral(dark ? .79f : .61f) : brush(t.foreground);
}

Brush Paint::accent() const {
    if (state.disabled) { return contrast ? brush(t.disabled) : neutral(dark ? .158f : .2169f); }
    return brush(t.accent, contrast ? 1.f : state.pressed ? .8f : state.hovered ? .9f : 1.f);
}

void Paint::fill(Rect r, float radius, Brush color) const {
    if (r.width > 0 && r.height > 0) { draw.context()->FillRoundedRectangle(rounded(r, radius), color); }
}

void Paint::outline(Rect r, float radius, Brush color, float width) const {
    if (r.width > width && r.height > width) {
        draw.context()->DrawRoundedRectangle(rounded(r, radius, width / 2), color, width);
    }
}

void Paint::focus(Rect r) const {
    if (!state.focusVisible || state.disabled) { return; }
    // Composia clips at the control edge. Keep both parts of the focus visual inside it.
    outline(r, t.radius, brush(contrast ? t.background : dark ? 0 : 0xffffff), 3);
    outline(r, t.radius, brush(t.focus), 2);
}

void Paint::button(Rect r, ButtonStyle style) const {
    const bool primary = style == ButtonStyle::accent;
    if (contrast) {
        const bool hot = !state.disabled && (state.hovered || state.pressed);
        const auto face = primary && !state.disabled ? t.accent : hot ? t.accentForeground : t.background;
        fill(r, t.radius, brush(face));
        outline(r, t.radius, brush(state.disabled ? t.disabled : hot ? t.accent : t.border));
        return;
    }
    if (style == ButtonStyle::subtle) {
        if (!state.disabled && (state.hovered || state.pressed)) {
            fill(r, t.radius, neutral(state.pressed ? (dark ? .042f : .024f) : (dark ? .061f : .037f)));
        }
        return;
    }
    if (primary) {
        fill(r, t.radius, accent());
        if (state.disabled || state.pressed) { return; }
    } else {
        const float opacity = state.disabled ? (dark ? .042f : .3f) : state.pressed ? (dark ? .0326f : .3f)
                              : state.hovered ? (dark ? .0837f : .5f) : (dark ? .0605f : .7f);
        fill(r, t.radius, brush(0xffffff, opacity));
    }
    // The raised edge is light along the top in dark mode and shaded along the bottom in light mode.
    outline(r, t.radius, primary ? brush(0xffffff, .08f) : neutral(dark ? .0698f : .0578f));
    if (state.pressed || state.disabled) { return; }
    const bool top = dark && !primary;
    const float y = r.y + (top ? 0 : r.height - 1);
    auto* dc = draw.context().get();
    auto edge = brush(top ? 0xffffff : 0, primary ? .22f : top ? .03f : .11f);
    dc->PushAxisAlignedClip({r.x, y, r.x + r.width, y + 1}, D2D1_ANTIALIAS_MODE_ALIASED);
    outline(r, t.radius, edge);
    dc->PopAxisAlignedClip();
}

} // namespace composia::winui3::detail
