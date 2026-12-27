#include <composia/WinUI3.hpp>
#include <composia/Controls.hpp>
#include <composia/ElementWindow.hpp>
#if __has_include(<composia/Text.hpp>)
#include <composia/Text.hpp>
#endif

namespace composia::winui3 {

#if __has_include(<composia/Text.hpp>)
void Theme::apply(Text& text, TextStyle style) const {
    auto look = text.style();
    const bool title = style == TextStyle::title;
    look.fontSize = tokens_.fontSize * (title ? 2 : 1);
    look.weight = title ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL;
    look.foreground = contrast_ ? windowText_ : tokens_.foreground;
    text.set_style(std::move(look));
}
#endif

void Theme::apply_tree(Element& root) const {
    namespace ui = controls;
    if (auto* button = dynamic_cast<ui::Button*>(&root)) { apply(*button); }
    else if (auto* toggle = dynamic_cast<ui::Toggle*>(&root)) { apply(*toggle); }
    else if (auto* group = dynamic_cast<ui::RadioGroup*>(&root)) { apply(*group); return; }
    else if (auto* slider = dynamic_cast<ui::Slider*>(&root)) { apply(*slider); }
#if __has_include(<composia/Progress.hpp>)
    else if (auto* progress = dynamic_cast<ui::Progress*>(&root)) { apply(*progress); }
#endif
    else if (auto* splitter = dynamic_cast<ui::Splitter*>(&root)) { apply(*splitter); }
    else if (auto* editor = dynamic_cast<TextBox*>(&root)) { apply(*editor); }
#if __has_include(<composia/Text.hpp>)
    else if (auto* label = dynamic_cast<Text*>(&root)) { apply(*label); }
#endif
    else if (auto* picker = dynamic_cast<ui::Picker*>(&root)) { apply(*picker); }
    else if (auto* list = dynamic_cast<ui::List*>(&root)) {
        // Realized rows are transient. The row renderer also covers future rows.
        apply(*list);
        return;
    }
    else if (auto* view = dynamic_cast<ui::ScrollView*>(&root)) { apply(*view); }

    const bool host = dynamic_cast<ui::PopupHost*>(&root) != nullptr;
    for (auto& child : root.children()) {
        apply_tree(*child);
        // A PopupHost's remaining child is an open picker's private layer.
        if (host) { break; }
    }
}

void Theme::apply(ElementWindow& window) const {
    window.elements().set_background(window_);
    if (window.top_level()) { window.set_dark_title_bar(dark_ && !contrast_); }
    window.set_dark_tooltips(dark_ && !contrast_);
    apply_tree(window.elements().root());
}

} // namespace composia::winui3
