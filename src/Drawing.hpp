#pragma once

#include <composia/WinUI3.hpp>
#include <composia/ScopedSurfaceDraw.hpp>
#include <composia/TextLayout.hpp>

namespace composia::winui3::detail {

using Brush = ID2D1SolidColorBrush*;
using controls::State;
using controls::StyleTokens;
using layout::Rect;

// Each renderer retains only the shaped text. Brushes belong to the current draw.
class Label {
public:
    [[nodiscard]] bool matches(std::wstring_view text) const noexcept { return text_ == text; }
    [[nodiscard]] float width() const { return layout_ ? layout_->metrics().width : 0; }
    // The size of the text on one line, without a limit.
    [[nodiscard]] layout::Size measure(std::wstring_view, float fontSize, DWRITE_TEXT_ALIGNMENT = DWRITE_TEXT_ALIGNMENT_LEADING);
    // A pressable shares one shaped label between measurement and painting.
    static std::shared_ptr<Label> attach(controls::Control&, float fontSize, float inset,
                                         DWRITE_TEXT_ALIGNMENT = DWRITE_TEXT_ALIGNMENT_LEADING);
    void paint(ScopedSurfaceDraw&, std::wstring_view, float fontSize, Rect, Brush,
               DWRITE_TEXT_ALIGNMENT = DWRITE_TEXT_ALIGNMENT_LEADING);
private:
    void prepare(IDWriteFactory7*, std::wstring_view, float, DWRITE_TEXT_ALIGNMENT);
    std::wstring text_;
    float size_{};
    std::optional<TextLayout> layout_;
};

struct Paint {
    ScopedSurfaceDraw& draw;
    const StyleTokens& t;
    State state;
    bool dark, contrast;

    Brush brush(std::uint32_t color, float alpha = 1) const { return draw.solid_brush(color, alpha); }
    Brush neutral(float alpha) const { return brush(dark ? 0xffffff : 0, alpha); }
    Brush text(bool accent = false) const;
    Brush accent() const;
    void fill(Rect, float radius, Brush) const;
    void outline(Rect, float radius, Brush, float width = 1) const;
    void focus(Rect) const;
    void button(Rect, ButtonStyle) const;
};

inline Rect bounds(const Element& element) {
    const auto b = element.bounds();
    return {0, 0, b.width, b.height};
}

} // namespace composia::winui3::detail
