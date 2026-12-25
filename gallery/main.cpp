#include <composia/WinUI3.hpp>
#include <composia/Application.hpp>
#include <composia/Controls.hpp>
#include <composia/ElementWindow.hpp>
#include <composia/ScopedSurfaceDraw.hpp>
#include <composia/Panel.hpp>
#include <composia/Text.hpp>
#include <algorithm>

using namespace composia;
namespace ui = composia::controls;

namespace {
int gallery(Application& app, int show, bool smoke) {
    auto page = std::make_shared<Element>(ElementLayout{.kind = ElementLayout::Kind::stack, .gap = 6,
                                                        .padding = layout::Insets::all(32)});
    auto scroll = std::make_shared<ui::ScrollView>(L"Gallery");
    scroll->set_content(page);
    std::vector<std::shared_ptr<Panel>> cards;
    std::shared_ptr<Text> title;
    auto section = [&](std::wstring name, auto... controls) {
        const bool heading = !title;
        auto row = std::make_shared<Panel>(Panel::Painter{}, ElementLayout{
            .kind = ElementLayout::Kind::flex, .axis = layout::Axis::horizontal, .gap = 12,
            .padding = heading ? layout::Insets{0, 0, 0, 12} : layout::Insets::all(16),
            .crossAlign = layout::Align::center});
        auto label = std::make_shared<Text>(std::move(name));
        label->set_flex_grow(1);
        if (heading) { title = label; }
        else { cards.push_back(row); }
        row->add(label);
        (row->add(controls), ...);
        page->add(row);
    };
    auto mode = std::make_shared<ui::Dropdown>(L"Theme", ui::Items::strings({L"System", L"Light", L"Dark"}));
    mode->set_selected(0);
    mode->set_preferred_size({120, 32});
    mode->set_flex_shrink(false);
    section(L"Control gallery", mode);

    auto box = std::make_shared<ui::Toggle>(L"Check box", true);
    auto toggle = std::make_shared<ui::Toggle>(L"Toggle switch", true);
    toggle->set_preferred_size({150, 32});
    auto radio = std::make_shared<ui::RadioGroup>(L"Size", std::vector<std::wstring>{L"Small", L"Medium", L"Large"},
                                                  1, layout::Axis::horizontal);
    auto slider = std::make_shared<ui::Slider>(L"Volume", 0, 100, 65);
    slider->set_preferred_size({300, 32});
    auto bar = std::make_shared<ui::Progress>(L"Progress", 0, 100, slider->value());
    bar->set_preferred_size({256, 4});
    auto ring = std::make_shared<ui::Progress>(L"Progress ring", 0, 100, slider->value());
    ring->set_preferred_size({32, 32});
    auto busy = std::make_shared<ui::Toggle>(L"Busy");
    auto updateProgress = [&] {
        const auto value = busy->checked() ? std::nullopt : std::optional{slider->value()};
        bar->set_value(value);
        ring->set_value(value);
    };
    auto track = slider->on_change([&](double) { updateProgress(); });
    auto showBusy = busy->on_change([&](bool) { updateProgress(); });
    auto field = std::make_shared<TextBox>(TextBox::Options{.name = L"City", .placeholder = L"Enter a city"}, L"London");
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
        busy->set_checked(false);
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
    section(L"Progress", busy, bar, ring);
    section(L"Text box", field);
    section(L"List view", cities);

    ElementWindow window{app, L"Composia WinUI 3", 664, 720, scroll};
    auto restyle = [&] {
        auto appearance = app.appearance();
        if (mode->selected() != 0) { appearance.dark = mode->selected() == 2; }
        const winui3::Theme theme{appearance};
        theme.apply(window);
        theme.apply(*reset, winui3::ButtonStyle::accent);
        theme.apply(*toggle, winui3::ToggleStyle::toggleSwitch);
        field->set_preferred_size({300, std::max(32.f, theme.tokens().fontSize * 1.5f + 11)});
        theme.apply(*ring, winui3::ProgressStyle::ring);
        theme.apply(*title, winui3::TextStyle::title);
        for (auto& card : cards) {
            card->set_painter([theme](ScopedSurfaceDraw& draw, layout::Size s) {
                if (s.width <= 1 || s.height <= 1) { return; }
                const D2D1_ROUNDED_RECT box{{.5f, .5f, s.width - .5f, s.height - .5f}, 8, 8};
                if (!theme.high_contrast()) {
                    draw.context()->FillRoundedRectangle(box, draw.solid_brush(0xffffff, theme.dark() ? .051f : .7f));
                }
                auto ink = theme.high_contrast() ? draw.solid_brush(theme.tokens().border) : draw.solid_brush(0, .058f);
                draw.context()->DrawRoundedRectangle(box, ink);
            });
        }
    };
    auto changed = mode->on_selection([&](ui::List::Index) { restyle(); });
    auto system = app.on_appearance_changed([&](const Appearance&) { restyle(); });
    restyle();
    if (smoke) {
        for (auto i : {1, 2}) {
            mode->set_selected(i);
            busy->set_checked(true);
            slider->set_value(i * 30);
            if (bar->value() || ring->value()) { return 1; }
            (void)window.snapshot({0, 0, 664, 680});
            busy->set_checked(false);
            if (bar->value() != slider->value() || ring->value() != slider->value()) { return 1; }
            (void)window.snapshot({0, 0, 664, 680});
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
