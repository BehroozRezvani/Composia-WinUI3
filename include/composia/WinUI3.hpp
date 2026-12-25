#pragma once

#include <composia/Control.hpp>

namespace composia {
class Text;
}

namespace composia::controls {
class List;
class Picker;
class ContextMenu;
class AutoSuggest;
class Progress;
}

namespace composia::winui3 {

enum class ToggleStyle { checkBox, toggleSwitch };
enum class ButtonStyle { standard, accent, subtle };
enum class ProgressStyle { bar, ring };
enum class TextStyle { body, title };

// A snapshot of the application appearance. Apply on the UI thread. Controls keep their
// own renderers and tokens, so the theme may go out of scope immediately after apply.
// Sizes are in DIPs. Set control-specific token overrides after applying the theme.
class Theme {
public:
    explicit Theme(const Appearance& = Appearance::current());
    [[nodiscard]] const controls::StyleTokens& tokens() const noexcept { return tokens_; }
    [[nodiscard]] bool dark() const noexcept { return dark_; }
    [[nodiscard]] bool high_contrast() const noexcept { return contrast_; }
    [[nodiscard]] bool animations() const noexcept { return animations_; }

    void apply(controls::Button&, ButtonStyle = ButtonStyle::standard) const;
    void apply(controls::Toggle&, ToggleStyle = ToggleStyle::checkBox) const;
    void apply(controls::RadioGroup&) const;
    void apply(controls::Slider&) const;
#if __has_include(<composia/Progress.hpp>)
    // Give a ring a square slot, for example 32 by 32 DIPs.
    void apply(controls::Progress&, ProgressStyle = ProgressStyle::bar) const;
#endif
    void apply(controls::Splitter&) const;
    // Applies the type size and padding, which can reset Composia's preferred size.
    void apply(TextBox&) const;
#if __has_include(<composia/Text.hpp>)
    void apply(Text&, TextStyle = TextStyle::body) const;
#endif
    void apply(controls::ScrollView&) const;
    void apply(controls::List&) const;
    void apply(controls::Picker&) const;
    void apply(controls::ContextMenu&) const;
    void apply(controls::AutoSuggest&) const;
    // Replace default renderers and tokens in an existing tree. Apply variants afterwards.
    // Style dynamically added controls and Items::content in their factories.
    void apply_tree(Element& root) const;
    void apply(ElementWindow&) const;
private:
    controls::StyleTokens tokens_;
    bool dark_, contrast_, animations_;
    std::uint32_t window_; // Contrast themes distinguish the window from a button face.
    std::uint32_t windowText_;
};

} // namespace composia::winui3
