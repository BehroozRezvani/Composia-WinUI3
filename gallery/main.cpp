#include <composia/WinUI3.hpp>
#include <composia/Application.hpp>
#include <composia/Controls.hpp>
#include <composia/ElementWindow.hpp>
#include <composia/ScopedSurfaceDraw.hpp>
#include <composia/TextLayout.hpp>
#include <algorithm>

using namespace composia;
namespace ui = composia::controls;

namespace {
// The application owns its page layout and headings.
class Section final : public Element {
public:
    Section(std::wstring name, bool title)
        : Element({.kind = ElementLayout::Kind::flex, .axis = layout::Axis::horizontal, .gap = 12,
                   .padding = title ? layout::Insets{0, 0, 0, 12} : layout::Insets::all(16),
                   .crossAlign = layout::Align::center}), name_(std::move(name)), title_(title) {
        auto space = std::make_shared<Element>();
        space->set_preferred_size({title ? 200.f : 120.f, title ? 40.f : 32.f});
        space->set_flex_grow(1);
        add(space);
    }
    void style(const winui3::Theme& theme) {
        tokens_ = theme.tokens();
        dark_ = theme.dark();
        contrast_ = theme.high_contrast();
        label_.reset();
        invalidate();
    }
private:
    void paint(ScopedSurfaceDraw& draw) override {
        const auto b = bounds();
        auto* dc = draw.context().get();
        if (!title_) {
            const D2D1_ROUNDED_RECT card{{.5f, .5f, b.width - .5f, b.height - .5f}, 8, 8};
            if (!contrast_) { dc->FillRoundedRectangle(card, draw.solid_brush(0xffffff, dark_ ? .051f : .7f)); }
            dc->DrawRoundedRectangle(card, contrast_ ? draw.solid_brush(tokens_.border) : draw.solid_brush(0, .058f));
        }
        if (!label_) {
            label_.emplace(draw.text_factory().get(), name_, tokens_.fontSize * (title_ ? 2 : 1),
                           title_ ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL);
            THROW_IF_FAILED(label_->layout()->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER));
        }
        const auto space = children().front()->bounds();
        if (space.width < 1) { return; }
        label_->resize(space.width, space.height);
        auto ink = draw.solid_brush(tokens_.foreground);
        dc->PushAxisAlignedClip({space.x, space.y, space.x + space.width, space.y + space.height}, D2D1_ANTIALIAS_MODE_ALIASED);
        dc->DrawTextLayout({space.x, space.y}, label_->layout().get(), ink);
        dc->PopAxisAlignedClip();
    }

    std::wstring name_;
    bool title_, dark_{}, contrast_{};
    ui::StyleTokens tokens_;
    std::optional<TextLayout> label_;
};

int gallery(Application& app, int show, bool smoke) {
    auto page = std::make_shared<Element>(ElementLayout{.kind = ElementLayout::Kind::stack, .gap = 6,
                                                        .padding = layout::Insets::all(32)});
    auto scroll = std::make_shared<ui::ScrollView>(L"Gallery");
    scroll->set_content(page);
    std::vector<std::shared_ptr<Section>> sections;
    auto section = [&](std::wstring name, auto... controls) {
        auto row = std::make_shared<Section>(std::move(name), sections.empty());
        (row->add(controls), ...);
        sections.push_back(row);
        page->add(row);
    };
    auto mode = std::make_shared<ui::Dropdown>(L"Theme", ui::Items::strings({L"System", L"Light", L"Dark"}));
    mode->set_selected(0);
    mode->set_preferred_size({138, 32});
    section(L"Control gallery", mode);

    auto box = std::make_shared<ui::Toggle>(L"Check box", true);
    auto toggle = std::make_shared<ui::Toggle>(L"Toggle switch", true);
    toggle->set_preferred_size({150, 32});
    auto radio = std::make_shared<ui::RadioGroup>(L"Size", std::vector<std::wstring>{L"Small", L"Medium", L"Large"},
                                                  1, layout::Axis::horizontal);
    auto slider = std::make_shared<ui::Slider>(L"Volume", 0, 100, 65);
    slider->set_preferred_size({300, 32});
    auto field = std::make_shared<TextBox>(TextBox::Options{.name = L"City"}, L"London");
    auto cities = std::make_shared<ui::List>(L"Cities", ui::Items::strings({
        L"London", L"Lisbon", L"Paris", L"Prague", L"Vienna", L"Stockholm"}), 36, 108);
    cities->set_preferred_size({300, 108});
    cities->select(0);
    auto choose = cities->on_selection([&](ui::List::Index i) {
        if (i) { field->set_text(cities->items().label(*i)); }
    });
    auto reset = std::make_shared<ui::Button>(L"Reset", [&] {
        box->set_checked(true);
        toggle->set_checked(true);
        radio->select(1);
        slider->set_value(65);
        cities->select(0);
        cities->reveal(0);
        field->set_text(L"London");
    });
    auto clear = std::make_shared<ui::Button>(L"Clear text", [&] { field->set_text(L""); });
    auto disabled = std::make_shared<ui::Button>(L"Disabled", [] {});
    disabled->set_enabled(false);
    section(L"Buttons", reset, clear, disabled);
    section(L"Toggles", box, toggle);
    section(L"Radio buttons", radio);
    section(L"Slider", slider);
    section(L"Text box", field);
    section(L"List view", cities);

    ElementWindow window{app, L"Composia WinUI 3", 664, 650, scroll};
    auto restyle = [&] {
        auto appearance = app.appearance();
        if (mode->selected() != 0) { appearance.dark = mode->selected() == 2; }
        const winui3::Theme theme{appearance};
        theme.apply(window);
        theme.apply(*reset, winui3::ButtonStyle::accent);
        theme.apply(*toggle, winui3::ToggleStyle::toggleSwitch);
        field->set_preferred_size({300, std::max(32.f, theme.tokens().fontSize * 1.5f + 11)});
        for (auto& row : sections) { row->style(theme); }
    };
    auto changed = mode->on_selection([&](ui::List::Index) { restyle(); });
    auto system = app.on_appearance_changed([&](const Appearance&) { restyle(); });
    restyle();
    if (smoke) {
        for (auto i : {1, 2}) {
            mode->set_selected(i);
            (void)window.snapshot({0, 0, 600, 560});
        }
        return 0;
    }
    window.show(show);
    return app.run();
}
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR args, int show) try {
    const bool smoke = std::wstring_view(args) == L"--smoke";
    Application app;
    const int result = gallery(app, show, smoke);
    app.close();
    return result;
} catch (...) {
    LOG_CAUGHT_EXCEPTION();
    return 1;
}
