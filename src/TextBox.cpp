#include "Drawing.hpp"
#include <composia/TextBox.hpp>
#include <d2d1effects.h>

namespace composia::winui3 {
namespace {
COLORREF color(std::uint32_t rgb) {
    return RGB(rgb >> 16, rgb >> 8, rgb);
}

// Rich Edit supplies the glyph coverage, including shaping, scrolling and password masking.
// Recolor its transparent layer without restyling the document during paint.
void disabled_text(ScopedSurfaceDraw& draw, TextBox& editor, std::uint32_t color, bool contrast) {
    auto* dc = draw.context().get();
    const auto r = editor.bounds();
    auto layer = D2D1::LayerParameters1({0, 0, r.width, r.height});
    const bool rich = [](const auto& options) {
        if constexpr (requires { options.richText; }) { return options.richText; }
        return false;
    }(editor.options());
    // Tinting the entire alpha mask would turn images and highlights into blocks.
    if (rich) {
        // Retain full document contrast when the user has requested it.
        if (contrast) {
            editor.draw_text(draw);
            return;
        }
        layer.opacity = .5f;
        dc->PushLayer(layer, nullptr);
        const auto pop = wil::scope_exit([&] { dc->PopLayer(); });
        editor.draw_text(draw);
        return;
    }
    wil::com_ptr<ID2D1Effect> ink;
    THROW_IF_FAILED(dc->CreateEffect(CLSID_D2D1Flood, ink.put()));
    THROW_IF_FAILED(ink->SetValue(D2D1_FLOOD_PROP_COLOR, D2D1::ColorF(color)));
    dc->PushLayer(layer, nullptr);
    const auto pop = wil::scope_exit([&] { dc->PopLayer(); });
    editor.draw_text(draw);
    dc->DrawImage(ink.get(), D2D1_INTERPOLATION_MODE_LINEAR, D2D1_COMPOSITE_MODE_SOURCE_IN);
}
}

void Theme::apply(TextBox& box) const {
    auto options = box.options();
    options.fontFamily = L"Segoe UI";
    options.fontSize = tokens_.fontSize;
    options.padding = 5.5f;
    options.foreground = color(tokens_.foreground);
    options.background = color(contrast_ ? tokens_.background : dark_ ? 0x1e1e1e : 0xffffff);
    options.selectionColor = color(tokens_.accent);
    options.selectedTextColor = color(tokens_.accentForeground);
    [](auto& style, COLORREF hint) {
        if constexpr (requires { style.placeholderColor = hint; }) { style.placeholderColor = hint; }
    }(options, color(contrast_ ? tokens_.foreground : dark_ ? 0xd0d0d0 : 0x626262));
    box.set_style(options);
    box.set_painter([t = tokens_, dark = dark_, contrast = contrast_](ScopedSurfaceDraw& draw, TextBox& editor) {
        const auto s = controls::state_of(editor);
        const detail::Paint p{draw, t, s, dark, contrast};
        const auto r = detail::bounds(editor);
        if (contrast) {
            // Rich Edit keeps the same foreground while hovered. Keep its matching face.
            p.fill(r, t.radius, p.brush(t.background));
            p.outline(r, t.radius, p.text());
        } else if (s.focused && !s.disabled) {
            p.fill(r, t.radius, p.brush(dark ? 0x1e1e1e : 0xffffff));
            p.outline(r, t.radius, p.neutral(.07f));
        } else {
            p.button(r, ButtonStyle::standard);
        }
        if (s.disabled) {
            disabled_text(draw, editor, t.disabled, contrast);
        } else {
            editor.draw_text(draw);
            editor.draw_caret(draw);
            const float height = s.focused ? 2 : 1;
            auto* dc = draw.context().get();
            auto ink = p.brush(s.focused ? t.accent : t.border);
            dc->PushAxisAlignedClip({0, r.height - height, r.width, r.height}, D2D1_ANTIALIAS_MODE_ALIASED);
            p.outline(r, t.radius, ink, height);
            dc->PopAxisAlignedClip();
        }
    });
}

} // namespace composia::winui3
