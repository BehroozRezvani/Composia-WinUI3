#include <composia/WinUI3.hpp>
#include "../src/Drawing.hpp"
#include "../src/Motion.hpp"
#include "../src/Rows.hpp"
#include <composia/Application.hpp>
#include <composia/TextLayout.hpp>
#include <composia/ScopedSurfaceDraw.hpp>
#include <composia/TextBox.hpp>
#include <composia/Panel.hpp>
#include <composia/Picker.hpp>
#if __has_include(<composia/Progress.hpp>)
#include <composia/Progress.hpp>
#endif
#include <composia/ElementWindow.hpp>
#if __has_include(<composia/Text.hpp>)
#include <composia/Text.hpp>
#endif
#include <algorithm>
#include <atomic>
#include <dwmapi.h>
#include <iostream>
#include <string_view>

using namespace composia;
namespace ui = composia::controls;
using winui3::Theme;

namespace {
void require(bool condition, const char* message) {
    if (!condition) { throw std::runtime_error(message); }
}

// Read a DIP position from the actual Composition atlas, including its BeginDraw offset.
std::uint32_t pixel(Application& app, ElementTree& tree, float x, float y, UINT dpi = 96, UINT width = 1, UINT height = 1) {
    using namespace winrt::Windows::Graphics::DirectX;
    const auto& graphics = app.graphics();
    auto surface = graphics.composition_device().CreateDrawingSurface({512, 512},
        DirectXPixelFormat::B8G8R8A8UIntNormalized, DirectXAlphaMode::Premultiplied);
    tree.update_layout();
    ScopedSurfaceDraw draw{surface, graphics, dpi};
    tree.paint(draw);
    auto* dc = draw.context().get();
    wil::com_ptr<ID2D1Bitmap1> copy;
    const auto properties = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        dc->GetPixelFormat());
    THROW_IF_FAILED(dc->CreateBitmap({width, height}, nullptr, 0, properties, copy.put()));
    const auto offset = draw.update_offset();
    const UINT32 left = offset.x + static_cast<UINT32>(x * dpi / 96);
    const UINT32 top = offset.y + static_cast<UINT32>(y * dpi / 96);
    const D2D1_RECT_U source{left, top, left + width, top + height};
    // CopyFromRenderTarget requires an empty clip stack. Restore the surface clip before finish.
    dc->PopAxisAlignedClip();
    const HRESULT copied = copy->CopyFromRenderTarget(nullptr, dc, &source);
    dc->PushAxisAlignedClip(draw.update_bounds(), D2D1_ANTIALIAS_MODE_ALIASED);
    THROW_IF_FAILED(copied);
    draw.finish();
    D2D1_MAPPED_RECT data;
    THROW_IF_FAILED(copy->Map(D2D1_MAP_OPTIONS_READ, &data));
    // Larger patches let tests find ink without depending on a particular glyph rasterizer.
    std::uint32_t color{};
    for (UINT row = 0; row < height; ++row) {
        for (UINT col = 0; col < width; ++col) {
            auto* b = data.bits + row * data.pitch + 4 * col;
            color = std::max(color, std::uint32_t((b[2] << 16) | (b[1] << 8) | b[0]));
        }
    }
    THROW_IF_FAILED(copy->Unmap());
    return color;
}

void motion() {
    using namespace winui3::detail;
    using namespace std::chrono_literals;
    require(!Theme{Appearance{.animations = false}}.animations(), "Ignored the system motion preference");
    Transition t;
    Frame first{Time{}, true};
    require(t.to(first, 0) == 0 && !first.moving, "An initial state started an animation");
    require(t.to(first, 1) == 0 && first.moving, "The first frame skipped the starting state");
    Frame mid{first.now + 40ms, true};
    const auto value = t.to(mid, 1);
    require(value > 0 && value < 1 && t.to(mid, 0) == value, "Reversing changed the displayed value");
    Frame end{mid.now + 167ms, true};
    require(t.to(end, 0) == 0 && !end.moving, "The transition did not finish");
    t.to(end, 1);
    Frame reduced{end.now + 5ms, false};
    require(t.to(reduced, 1) == 1 && !reduced.moving, "Disabling animations left a transition running");
}

void buttons(Application& app) {
    // An advance only a fraction over an integer must still round up at the label's own width.
    [](auto target, IDWriteFactory7* factory) {
        if constexpr (requires { target->set_label_measure({}); }) {
            ElementTree layout(target);
            layout.set_viewport({400, 80});
            Theme{Appearance{}}.apply(*target);
            layout.update_layout();
            wil::com_ptr<IDWriteFontCollection> fonts;
            THROW_IF_FAILED(static_cast<IDWriteFactory*>(factory)->GetSystemFontCollection(fonts.put()));
            UINT32 index;
            BOOL variable;
            THROW_IF_FAILED(fonts->FindFamilyName(L"Segoe UI Variable Text", &index, &variable));
            TextLayout reference(factory, target->name(), 14, DWRITE_FONT_WEIGHT_NORMAL,
                                 variable ? L"Segoe UI Variable Text" : L"Segoe UI");
            reference.resize(400, 80);
            require(target->desired_size().width >= reference.metrics().widthIncludingTrailingWhitespace + 24,
                    "Centered text would trim at its requested width");
        }
    }(std::make_shared<ui::Button>(L"Open all files", [] {}), app.graphics().text_factory().get());
    auto checkSize = [](auto& button) {
        if constexpr (requires { button.set_name(L"Download"); }) {
            button.set_name(L"Download the selected files");
            require(button.name() == L"Download the selected files", "Accessible button name was not updated");
        }
    };
    int clicks{};
    auto button = std::make_shared<ui::Button>(L"Save", [&] { ++clicks; });
    ElementTree tree(button);
    tree.set_viewport({120, 32});
    const Theme theme{Appearance{.textScale = 1.25f, .accent = 0x176951}};
    tree.set_background(theme.tokens().background);
    theme.apply(*button, winui3::ButtonStyle::accent);
    require(button->tokens().fontSize == 17.5f, "Ignored Windows text size");
    require(pixel(app, tree, 10, 16) == 0x176951, "Accent fill is missing");
    tree.pointer({PointerEvent::Kind::down, {10, 16}, PointerEvent::Button::left});
    require(pixel(app, tree, 10, 16, 120) != 0x176951, "Pressed button looks unchanged");
    tree.pointer({PointerEvent::Kind::up, {150, 16}, PointerEvent::Button::left});
    require(clicks == 0 && !button->state().pressed, "A cancelled press ran the command");
    tree.focus(button.get());
    tree.key({VK_RETURN, true});
    require(clicks == 1, "Keyboard invocation failed");
    button->set_enabled(false);
    Theme{Appearance{.highContrast = true, .colors = {.buttonFace = 0x224466}}}.apply(*button);
    require(pixel(app, tree, 10, 16, 192) == 0x224466, "Ignored contrast theme button face");
    theme.apply(*button);
    tree.set_viewport({600, 100});
    checkSize(*button);
    tree.update_layout();
    if (button->name() != L"Save") {
        require(button->desired_size().width > 160, "Button width did not follow the new label");
        require(button->desired_size().height > 32, "Button height did not follow the text scale");
    }
}

// Wait for the renderer or the compositor, independent of the machine's frame rate.
void wait_for(auto ready, const char* failure) {
    const auto deadline = GetTickCount64() + 3000;
    while (!ready()) {
        require(GetTickCount64() < deadline, failure);
        MsgWaitForMultipleObjectsEx(0, nullptr, 30, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        MSG message{};
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
}

void next_frame(ElementTree& tree) {
    wait_for([&] { return tree.take_dirty_bounds(); }, "An animation did not request another frame");
}

void motion_lifetime() {
    using winui3::detail::Motion;
    auto target = std::make_shared<Element>();
    ElementTree tree(target);
    tree.set_viewport({50, 50});
    (void)tree.take_dirty_bounds();
    bool stale{};
    for (int i = 0; i < 100; ++i) {
        Motion abandoned{true};
        abandoned.request([&] { stale = true; }, 1);
    }
    Motion reduced{false};
    reduced.request([&] { stale = true; }, 1);
    Motion live{true};
    int paints{};
    live.request([&] { stale = true; }, 500);
    live.request([&] { ++paints; target->invalidate(); });
    next_frame(tree);
    require(!stale && paints == 1, "A cancelled or superseded repaint ran");
}

void choices(Application& app) {
    Theme theme{Appearance{.dark = true}};
    auto box = std::make_shared<ui::Toggle>(L"Updates", true);
    auto radios = std::make_shared<ui::RadioGroup>(L"Sort", std::vector<std::wstring>{L"Date", L"Size"});
    auto panel = std::make_shared<Element>(ElementLayout{ElementLayout::Kind::stack});
    panel->add(box);
    panel->add(radios);
    ElementTree tree(panel);
    tree.set_viewport({160, 100});
    theme.apply(*box);
    theme.apply(*radios);
    require(pixel(app, tree, 4, 11) == theme.tokens().accent, "Missing check box fill");
    box->set_checked(false);
    theme.apply(*box);
    pixel(app, tree, 8, 19);
    box->set_checked(true);
    require(pixel(app, tree, 8, 19) == theme.tokens().accent, "The checkmark appeared all at once");
    Theme{Appearance{.dark = true, .animations = false}}.apply(*box);
    require(pixel(app, tree, 8, 19) != theme.tokens().accent, "The final checkmark is missing");
    theme.apply(*box, winui3::ToggleStyle::toggleSwitch);
    require(pixel(app, tree, 30, 16) == theme.tokens().accentForeground, "Switch knob is on the wrong side");
    tree.focus(box.get());
    tree.key({VK_SPACE, true});
    tree.key({VK_SPACE, false});
    require(!box->checked(), "Switch did not toggle");
    theme.apply(*box, winui3::ToggleStyle::toggleSwitch);
    pixel(app, tree, 10, 16);
    box->set_checked(true);
    (void)tree.take_dirty_bounds();
    require(pixel(app, tree, 10, 16) == theme.tokens().accentForeground,
            "The knob jumped to the opposite end on the first frame");
    next_frame(tree);
    const auto deadline = GetTickCount64() + 3000;
    while (pixel(app, tree, 30, 16) != theme.tokens().accentForeground) {
        require(GetTickCount64() < deadline, "The switch never arrived");
        next_frame(tree);
    }
    box->set_checked(false);
    const Theme contrast{Appearance{.highContrast = true, .animations = false,
        .colors = {.window = 0x222222, .buttonFace = 0, .buttonText = 0xffffff,
                   .highlight = 0x00ffff, .highlightText = 0x201020, .grayText = 0xb0b0b0}}};
    contrast.apply(*box);
    tree.pointer({PointerEvent::Kind::move, {10, 16}});
    require(pixel(app, tree, 4, 11) == 0x201020, "Hover looks like a checked box");
    box->set_checked(true);
    require(pixel(app, tree, 4, 11) == 0xffffff, "Checked hover lost its contrast state");
    box->set_enabled(false);
    require(pixel(app, tree, 4, 11) == 0xb0b0b0, "Disabled check box ignored GrayText");
    box->set_enabled(true);
    tree.focus(box.get());
    tree.key({VK_TAB, true});
    tree.key({VK_DOWN, true});
    require(radios->selected() == 1 && pixel(app, tree, 10, 80) == theme.tokens().accent,
            "Radio selection was delayed or the dot skipped its first frame");
    Theme{Appearance{.dark = true, .animations = false}}.apply(*radios);
    require(pixel(app, tree, 10, 80) == theme.tokens().accentForeground,
            "Reduced motion left the radio indicator in transit");
}

void continuous_progress() {
    using namespace winui3::detail;
    for (int interval : {8, 16}) {
        Transition progress;
        float shown{};
        for (int i = 0; i <= 100; ++i) {
            Frame frame{Time{} + std::chrono::milliseconds{i * interval}, true};
            shown = progress.to(frame, i / 100.f, normal, Transition::Curve::decelerate);
        }
        require(shown >= .95f && shown < 1, "A continuous stream of values left progress behind");
    }
}

void ranges(Application& app) {
    continuous_progress();
#if __has_include(<composia/Progress.hpp>)
    auto progress = std::make_shared<ui::Progress>(L"Copy", 20, 80, 50);
    ElementTree display(progress);
    display.set_viewport({100, 12});
    const Theme look{Appearance{.accent = 0x17495c}};
    look.apply_tree(*progress);
    require(pixel(app, display, 25, 6) == 0x17495c && pixel(app, display, 75, 6) != 0x17495c,
            "Progress did not honor a nonzero minimum");
    progress->set_value(80);
    require(progress->value() == 80 && pixel(app, display, 75, 6) != 0x17495c,
            "The progress animation delayed the value or skipped its start");
    progress->set_value(50);
    display.set_viewport({40, 40});
    look.apply(*progress, winui3::ProgressStyle::ring);
    require(pixel(app, display, 38, 20) == 0x17495c && pixel(app, display, 2, 20) != 0x17495c,
            "Ring did not advance clockwise");
    progress->set_value(80);
    require(pixel(app, display, 2, 20) != 0x17495c, "The ring jumped to its new value");
    Theme{Appearance{.animations = false, .accent = 0x17495c}}.apply(*progress, winui3::ProgressStyle::ring);
    require(pixel(app, display, 2, 20) == 0x17495c, "Reduced motion did not finish the ring");
    progress->set_value(std::nullopt);
    require(pixel(app, display, 20, 20) == 0x17495c, "Busy progress has no cue");
    look.apply(*progress, winui3::ProgressStyle::ring);
    (void)display.take_dirty_bounds();
    require(pixel(app, display, 20, 2) == 0x17495c, "The rotating ring did not start at twelve o'clock");
    next_frame(display);
    require(pixel(app, display, 20, 20) != 0x17495c, "Busy ring drew the stationary cue");
    look.apply(*progress);
    display.set_viewport({100, 12});
    (void)display.take_dirty_bounds();
    require(pixel(app, display, 50, 6) == 0x17495c, "The busy bar did not start with a visible segment");
    next_frame(display);
    progress->set_value(20);
    require(pixel(app, display, 50, 6) != 0x17495c, "Busy motion leaked into an empty bar");
#endif
    const Theme theme{Appearance{}};
    for (auto axis : {layout::Axis::horizontal, layout::Axis::vertical}) {
        const bool vertical = axis == layout::Axis::vertical;
        auto slider = std::make_shared<ui::Slider>(L"Gain", -50, 50, 25, 1, 10, axis);
        theme.apply(*slider);
        ElementTree tree(slider);
        tree.set_viewport(vertical ? layout::Size{32, 200} : layout::Size{200, 32});
        require(pixel(app, tree, vertical ? 16 : 150, vertical ? 50 : 16) == theme.tokens().accent,
                "Slider thumb did not use the range and axis");
        require((pixel(app, tree, vertical ? 21 : 155, vertical ? 50 : 16) >> 16) > 128,
                "The resting thumb did not scale down inside the white disc");
        tree.pointer({PointerEvent::Kind::move, {10, 10}});
        require((pixel(app, tree, vertical ? 21 : 155, vertical ? 50 : 16) >> 16) > 128,
                "The slider thumb jumped to the hover size");
        require(pixel(app, tree, vertical ? 16 : 150, vertical ? 50 : 16) != theme.tokens().accent,
                "The slider thumb ignored hover");
        Theme{Appearance{.animations = false}}.apply(*slider);
        require((pixel(app, tree, vertical ? 21 : 155, vertical ? 50 : 16) >> 16) < 128,
                "The slider thumb did not expand without motion");
        auto splitter = std::make_shared<ui::Splitter>(L"Divider", 0, 200, 100, axis);
        theme.apply(*splitter);
        ElementTree panes(splitter);
        panes.set_viewport(vertical ? layout::Size{200, 9} : layout::Size{9, 200});
        const auto idle = pixel(app, panes, 4, 4);
        panes.pointer({PointerEvent::Kind::move, {4, 4}});
        require(pixel(app, panes, 4, 4) != idle && splitter->state().hovered,
                "No pointer feedback on the divider");
    }
}

void editing(Application& app) {
    auto box = std::make_shared<TextBox>(TextBox::Options{.name = L"Name", .maxLength = 16}, L"London");
    box->select(1, 3);
    const Theme theme{Appearance{.dark = true}};
    theme.apply(*box);
    require(box->text() == L"London" && box->selection().start == 1 && box->selection().end == 3 &&
            box->options().maxLength == 16, "Styling replaced the editor state");
    ElementTree tree(box);
    tree.set_viewport({160, 32});
    tree.focus(box.get());
    require(pixel(app, tree, 80, 31) == theme.tokens().accent, "Focused editor has no accent underline");
    box->set_enabled(false);
    Theme{Appearance{.highContrast = true, .colors = {.buttonText = 0xffffff, .grayText = 0xe05020}}}.apply(*box);
    const auto ink = pixel(app, tree, 4, 4, 96, 80, 24);
    require((ink >> 16) > 120 && (ink & 255) < 50 && pixel(app, tree, 100, 16) == 0,
            "Disabled Rich Edit glyphs did not use GrayText on the control face");
}

void scrollbars(Application& app) {
    const auto pump = [](int delay) {
        auto clock = std::make_shared<Element>();
        ElementTree signals(clock);
        signals.set_viewport({1, 1});
        (void)signals.take_dirty_bounds();
        winui3::detail::Motion wake{true};
        wake.request([&] { clock->invalidate(); }, delay);
        next_frame(signals);
    };
    for (auto axis : {layout::Axis::vertical, layout::Axis::horizontal}) {
        const bool vertical = axis == layout::Axis::vertical;
        auto view = std::make_shared<ui::ScrollView>(L"Files", axis, 100);
        auto content = std::make_shared<Element>();
        content->set_preferred_size({400, 400});
        view->set_content(content);
        Theme{Appearance{}}.apply(*view);
        ElementTree tree(view);
        tree.set_background(0xffffff);
        tree.set_viewport({100, 100});
        auto thumb = [&](float across) { return pixel(app, tree, vertical ? across : 10, vertical ? 10 : across); };
        const bool autoHide = winui3::detail::auto_hide_scrollbars();
        require((thumb(97) == 0xffffff) == autoHide, "The idle scrollbar ignored the Windows preference");
        tree.pointer({PointerEvent::Kind::move, vertical ? layout::Point{96, 10} : layout::Point{10, 96}});
        (void)tree.take_dirty_bounds();
        require(thumb(94) == 0xffffff, "The scrollbar expanded in a single frame");
        const auto deadline = GetTickCount64() + 3000;
        do {
            next_frame(tree);
            require(GetTickCount64() < deadline, "Scrollbar did not expand");
        } while (thumb(94) == 0xffffff);
        if (vertical && autoHide) {
            // Hold the pointer still longer than the hide delay, without any paints.
            Theme{Appearance{}}.apply(*view);
            require(thumb(97) != 0xffffff, "The hovered scrollbar disappeared");
            pump(950);
            tree.pointer_leave();
            thumb(97);
            pump(250);
            require(thumb(97) != 0xffffff, "The fade started before the hold after leaving");
            const auto limit = GetTickCount64() + 3000;
            do {
                next_frame(tree);
                require(GetTickCount64() < limit, "The idle scrollbar did not fade");
            } while (thumb(97) != 0xffffff);
            // An eight-bit pixel can round to white before the curve reaches zero.
            // Finish the transition, then verify a settled paint asks for no more frames.
            pump(winui3::detail::fast);
            require(thumb(97) == 0xffffff, "The scrollbar returned without input");
            (void)tree.take_dirty_bounds();
            pump(64);
            require(!tree.take_dirty_bounds(), "An idle scrollbar kept scheduling repaint");
        }
        tree.pointer_leave();
        Theme{Appearance{.animations = false}}.apply(*view);
        require(thumb(94) == 0xffffff && thumb(97) != 0xffffff, "Reduced motion hid the thin scrollbar");
    }
}

void rows(Application& app) {
    const Theme theme{Appearance{}};
    ui::Items items{.count = 10000, .label = [](std::size_t i) { return std::to_wstring(i); }};
    auto list = std::make_shared<ui::List>(L"Results", std::move(items));
    list->set_scrollbar(false);
    theme.apply(*list);
    ElementTree tree(list);
    tree.set_viewport({200, 96});
    list->select(0);
    require(pixel(app, tree, 5, 16) == theme.tokens().accent && list->realized_count() < 10,
            "Selection is missing or the list lost virtualization");
    tree.set_background(0xffffff);
    const auto selected = pixel(app, tree, 120, 16);
    tree.pointer({PointerEvent::Kind::move, {60, 16}});
    require(pixel(app, tree, 120, 16) > selected, "Selected hover should use the lighter tertiary fill");
    list->select(1);
    (void)tree.take_dirty_bounds();
    require(pixel(app, tree, 5, 48) != theme.tokens().accent && list->selected() == 1,
            "The next marker jumped or selection waited for motion");
    next_frame(tree);
    const auto deadline = GetTickCount64() + 3000;
    while (pixel(app, tree, 5, 48) != theme.tokens().accent) {
        require(GetTickCount64() < deadline, "The selection marker did not arrive");
        next_frame(tree);
    }
    require(list->realized_count() < 10, "Animating selection realized offscreen rows");
    list->set_items(ui::Items::strings({L"One", L"Two"}));
    list->select(0);
    require(pixel(app, tree, 5, 16) == theme.tokens().accent, "New rows inherited an old marker transition");
    // AutoSuggest can replace its results while the first label stays the same.
    winui3::detail::set_rows(*list, winui3::detail::rows(*list, theme));
    require(pixel(app, tree, 5, 16) == theme.tokens().accent, "The suggestion marker is missing");
    list->set_items(ui::Items::strings({L"One"}));
    require(pixel(app, tree, 5, 16) != theme.tokens().accent, "The old suggestion stayed marked");
    // The default context menu width leaves room for this entire label and shortcut.
    auto entry = ui::Items::strings({L"Copy as path"});
    entry.checked = [](std::size_t) { return std::optional{true}; };
    auto menu = std::make_shared<ui::List>(L"Commands", entry, 32, 32, ui::ListRole::menu);
    ElementTree popup(menu);
    popup.set_viewport({200, 32});
    Theme{Appearance{.dark = true}}.apply(*menu);
    const auto lastLetter = pixel(app, popup, 110, 4, 96, 14, 24);
    entry.accelerator = [](std::size_t) { return L"Ctrl+C"; };
    menu->set_items(entry);
    require(lastLetter && pixel(app, popup, 110, 4, 96, 14, 24) == lastLetter,
            "Shortcut reserved unused space and truncated the label");
    // The label begins as far from its edge as the shortcut ends from the other one.
    entry.checked = [](std::size_t) { return std::optional{false}; };
    menu->set_items(entry);
    require(pixel(app, popup, 6, 4, 96, 10, 24) == pixel(app, popup, 5, 16) && pixel(app, popup, 16, 4, 96, 8, 24) == lastLetter &&
            pixel(app, popup, 184, 4, 96, 10, 24) == pixel(app, popup, 5, 16) && pixel(app, popup, 170, 4, 96, 14, 24) > 0x808080,
            "A menu without a check mark kept its column empty");

    // The measured size shows all of a label and its shortcut. An ellipsis in place of the last letter has nothing at its height.
    for (const float font : {14.f, 21.f}) {
        entry.level = {};
        for (const auto& [checked, shortcut] : {std::pair{false, false}, {false, true}, {true, true}}) {
            entry.checked = [checked](std::size_t) { return std::optional{checked}; };
            entry.accelerator = {};
            if (shortcut) { entry.accelerator = [](std::size_t) { return L"Ctrl+Shift+Alt+h"; }; }
            auto fitting = std::make_shared<ui::List>(L"Commands", entry, 40, 40, ui::ListRole::menu);
            Theme{Appearance{.dark = true, .textScale = font / 14}}.apply(*fitting);
            const auto width = winui3::detail::measure_menu(*fitting, font).width;
            const auto label = winui3::detail::Label{}.measure(L"Copy as path", font).width;
            const auto ink = [&](float viewport, float x) {
                ElementTree tree(fitting);
                tree.set_viewport({viewport, 40});
                return pixel(app, tree, x, 20 - .32f * font, 96, static_cast<UINT>(.7f * font), 3) > 0x606060;
            };
            const float end = 16 + (checked ? 24 : 0) + label - .7f * font;
            require(ink(width, end) && ink(width, width - 16 - .7f * font), "A menu of the measured size cut its text");
            if (!shortcut) { require(!ink(width - 8, end), "The test does not see a cut label"); }
            entry.level = [](std::size_t) { return std::size_t{2}; };
            fitting->set_items(entry);
            require(winui3::detail::measure_menu(*fitting, font).width >= width + (shortcut ? 0 : 52), "The levels of a menu have no room");
            require(ink(winui3::detail::measure_menu(*fitting, font).width, end + 52), "The levels of a menu cut its text");
            entry.level = {};
        }
    }

    // Checking one row of a menu that stays open moves the labels of all, whether the menu is on its own or in a popup.
    auto options = ui::Items::strings({L"Wrap", L"", L"Wrap"});
    bool wrapped = false;
    options.separator = [](std::size_t i) { return i == 1; };
    options.checked = [&](std::size_t i) {
        require(i != 1, "Asked a separator for its check");
        return std::optional{i == 0 && wrapped};
    };
    options.staysOpen = [](std::size_t) { return true; };
    for (const bool alone : {true, false}) {
        const Theme night{Appearance{.dark = true}};
        auto open = std::make_shared<ui::List>(L"Options", options, 32, 80, ui::ListRole::menu);
        night.apply(*open);
        std::shared_ptr<Element> root = open;
        if (!alone) {
            winui3::detail::set_rows(*open, winui3::detail::rows(*open, night)); // As a popup, which only reads its list
            root = std::make_shared<Element>();
            root->add(open);
        }
        ElementTree window(root);
        window.set_viewport({200, 80});
        const auto last = [&] { return pixel(app, window, 16, 4 + 32 + ui::List::separatorHeight, 96, 8, 24); };
        wrapped = false;
        require(last() == lastLetter, "The last label does not begin at the edge");
        for (const bool on : {true, false}) {
            wrapped = on;
            open->refresh(0);
            (void)window.take_dirty_bounds();
            require((last() < lastLetter) == on, "A label is not beside the column of the check marks");
            const auto damage = window.take_dirty_bounds();
            require(damage && damage->y + damage->height > 32 + ui::List::separatorHeight,
                    "The other labels were not painted again");
        }
    }

    auto commands = ui::Items::strings({L"Copy as path", L"", L"Folder"});
    commands.checked = [](std::size_t i) { return std::optional<bool>{i == 0}; };
    commands.accelerator = [](std::size_t i) { return i == 0 ? L"Ctrl+C" : L""; };
    commands.separator = [](std::size_t i) { return i == 1; };
    commands.level = [](std::size_t) { return 0u; };
    commands.expanded = [](std::size_t i) { return i == 2 ? std::optional{true} : std::nullopt; };
    list->set_items(std::move(commands));
    tree.pointer_leave();
    require(pixel(app, tree, 60, 36) != 0xffffff && pixel(app, tree, 60, 35) == 0xffffff,
            "Separator does not occupy its own row");
    tree.set_background(0);
    Theme{Appearance{.dark = true}}.apply(*list);
    require(pixel(app, tree, 14, 51, 96, 13, 12) > 0 && pixel(app, tree, 150, 4, 96, 34, 24) > 0,
            "Tree marker or accelerator was omitted");
}

template<class Field>
void dropdown_frame(Application& app, const std::shared_ptr<Field>& field) {
    if constexpr (requires { typename Field::PopupPresentation; }) {
        field->set_offset({20, 100});
        field->set_preferred_size({120, 32});
        auto panel = std::make_shared<Element>(ElementLayout{ElementLayout::Kind::canvas});
        panel->add(field);
        ElementTree tree(std::make_shared<ui::PopupHost>(panel));
        tree.set_viewport({180, 240});
        tree.set_background(0x543210);
        tree.update_layout();
        constexpr bool separate = requires(typename Field::PopupPresentation p) { p.verticalPadding; };
        constexpr float left = separate ? 20 : 15, right = separate ? 140 : 145;
        constexpr float edge = 5;
        for (bool dark : {false, true}) {
            Theme theme{Appearance{.dark = dark, .animations = false, .accent = 0x734da0}};
            theme.apply(*field);
            for (std::size_t row : {0u, 1u, 2u}) {
                field->set_selected(row);
                require(field->open(), "The themed dropdown did not open");
                const auto box = field->popup().viewport_bounds();
                const auto frame = field->popup().parent()->viewport_bounds();
                require(frame.height == 121 && frame.width == right - left && box.y == frame.y + edge,
                        "The popup needs five DIPs above and below its three 37 DIP rows");
                const float top = box.y - edge;
                require(box.x == 20 && box.width == 120 && box.height == 111 &&
                        top == 98.f - edge - 37 * row, "The opening row did not line up with the trigger");
                const auto background = field->popup().tokens().background;
                require(pixel(app, tree, left, top + 1) == 0x543210 &&
                        pixel(app, tree, left + 4, top + 6) == background &&
                        pixel(app, tree, right - 1, top + 111 + 2 * edge - 2) == 0x543210,
                        "The popup frame lost its rounded corners");
                require(pixel(app, tree, left + 5, 116) == background &&
                        pixel(app, tree, left + 8, 116) == theme.tokens().accent &&
                        pixel(app, tree, right - 9, 116) != background &&
                        pixel(app, tree, right - 6, 116) == background &&
                        pixel(app, tree, left + 6, 100) == background &&
                        pixel(app, tree, right - 7, 132) == background,
                        "The highlight or accent crowded the frame");
                require(pixel(app, tree, left + 8, 116, 144) == theme.tokens().accent,
                        "The selected row lost its accent at 150 percent");
                Theme{Appearance{.dark = !dark}}.apply(*field);
                require(!field->expanded() && field->selected() == row, "Restyling kept the old popup frame");
                theme.apply(*field);
            }
        }
        Theme{Appearance{}}.apply(*field);
        field->set_selected(1);
        for (int attempt = 0; attempt < 2; ++attempt) {
            require(field->open(), "The animated popup did not reopen");
            (void)tree.take_dirty_bounds();
            require(pixel(app, tree, 90, 62) == 0x543210, "The popup did not start at the selected row");
            next_frame(tree);
            const auto deadline = GetTickCount64() + 3000;
            while (pixel(app, tree, 90, 62) == 0x543210) {
                require(GetTickCount64() < deadline, "The popup never opened fully");
                next_frame(tree);
            }
            require(field->selected() == 1 && field->focused(), "Motion changed selection or focus");
            field->close();
        }
        field->set_selected(0);
        require(field->open() && pixel(app, tree, left + 8, 116) == field->tokens().accent,
                "The first frame on reopening showed the old selection");
        field->close();

        // Each pixel() call paints a new frame. Reopen to sample the initial split.
        require(field->open(), "The first-row dropdown did not open");
        const auto first = field->popup().viewport_bounds();
        require(pixel(app, tree, 95, first.y + 50) != 0x543210,
                "The initial split did not extend into the second row");
        field->close();

        // A clamped frame can put the selected row at the opposite end
        // from the field. Sample outside the field on the first paint.
        for (bool top : {true, false}) {
            field->set_offset({20, top ? 0.f : 208.f});
            field->set_selected(top ? 2 : 0);
            tree.update_layout();
            require(field->open(), "The dropdown did not open at the host edge");
            require(pixel(app, tree, 90, top ? 40 : 200) != 0x543210,
                    "The hosted split opened away from its field");
            field->close();
        }

        field->set_offset({20, 20});
        tree.set_viewport({180, 80});
        tree.update_layout();
        require(field->open() && field->popup().scroll_limit() > 0, "Expected a short popup");
        (void)pixel(app, tree, 90, 60);
        tree.set_viewport({180, 240});
        tree.update_layout();
        const auto grown = field->popup().viewport_bounds();
        require(field->expanded() && !field->popup().scroll_limit() &&
                pixel(app, tree, 90, grown.y + 100) != 0x543210,
                "Growing the host replayed the reveal of an already open dropdown");
        field->close();

        // A hosted scrollbar paints outside the row renderer. Never show a
        // full-height background with the rest of the rows clipped away.
        field->set_items(ui::Items::strings({
            L"Light", L"Dark", L"Custom", L"Blue", L"Pink", L"Green", L"Red", L"Orange"}));
        field->set_selected(1);
        Theme{Appearance{.dark = true}}.apply(*field);
        require(field->open(), "The scrolling dropdown did not open");
        const auto scroll = field->popup().viewport_bounds();
        require(field->popup().scroll_limit() > 0, "Expected a scrolling popup");
        const auto y = scroll.y + 3 * 37 + 5;
        require(pixel(app, tree, scroll.x + 13, y, 96, 60, 27) > 0x808080,
                "The scrolling dropdown opened with blank rows");
        field->close();
    }
}

void popups(Application& app) {
    {
        auto trigger = std::make_shared<ui::Dropdown>(L"Size", ui::Items::strings({L"Small"}));
        Theme{Appearance{}}.apply(*trigger);
        ElementTree tree(trigger);
        tree.set_viewport({120, 32});
        tree.set_background(0xffffff);
        pixel(app, tree, 102, 19);
        tree.pointer({PointerEvent::Kind::down, {10, 16}, PointerEvent::Button::left});
        (void)tree.take_dirty_bounds();
        const auto before = pixel(app, tree, 102, 19);
        next_frame(tree);
        Theme{Appearance{.animations = false}}.apply(*trigger);
        require(pixel(app, tree, 102, 19) < before, "The dropdown chevron did not move on press");
    }
    dropdown_frame(app, std::make_shared<ui::Dropdown>(L"Theme", ui::Items::strings({L"Light", L"Dark", L"Custom"})));
    Theme theme{Appearance{}};
    auto field = std::make_shared<ui::Dropdown>(L"Color", ui::Items::strings({L"Blue", L"Green"}));
    field->set_selected(0);
    theme.apply(*field);
    require(field->tokens().background == field->popup().tokens().background,
            "Popup window and list have different backgrounds");
    auto panel = std::make_shared<Element>(ElementLayout{ElementLayout::Kind::stack});
    panel->add(field);
    ElementTree tree(std::make_shared<ui::PopupHost>(panel));
    tree.set_viewport({200, 160});
    tree.update_layout();
    require(field->open(), "The hosted popup did not open");
    const auto list = field->popup().viewport_bounds();
    const float marker = list.x + winui3::detail::DropdownMetrics::inset + 2;
    require(pixel(app, tree, marker, list.y + list.height / 4) == theme.tokens().accent,
            "The hosted popup did not draw the selected item");
    tree.key({VK_DOWN, true});
    tree.key({VK_ESCAPE, true});
    require(!field->expanded() && field->selected() == 0, "Escape committed the preview");
    ui::ContextMenu menu(L"Actions", ui::Items::strings({L"Copy"}));
    theme.apply(menu);
    auto editor = std::make_shared<TextBox>(TextBox::Options{.name = L"City"});
    ElementWindow window{app, L"Suggestions", 200, 100, editor};
    ui::AutoSuggest suggestions(window, editor, [](std::wstring, ui::AutoSuggest::Reply reply) {
        reply({L"London"});
    });
    theme.apply(suggestions);
    require(suggestions.popup().tokens().background == field->popup().tokens().background,
            "Suggestions do not share the popup palette");
}

// A highlight in the first or the last row is as far from the edges of its popup on all sides.
void even_edges(Application& app, ElementTree& tree, layout::Rect popup, std::uint32_t background) {
    const float middle = popup.x + popup.width / 2, right = popup.x + popup.width;
    for (const bool last : {false, true}) {
        const float edge = last ? popup.y + popup.height : popup.y, in = last ? -1.f : 1.f;
        tree.pointer({PointerEvent::Kind::move, {middle, edge + 16 * in}});
        const auto shows = [&](float x, float y) { return pixel(app, tree, x, y) != background; };
        require(!shows(middle, edge + 3.5f * in) && shows(middle, edge + 4.5f * in), "A menu crowds its first or last row");
        require(!shows(popup.x + 3.5f, edge + 16 * in) && shows(popup.x + 4.5f, edge + 16 * in) &&
                !shows(right - 3.5f, edge + 16 * in) && shows(right - 4.5f, edge + 16 * in), "A menu crowds the sides of a row");
    }
}

template<class Menu>
void hosted_menu(Application& app, const std::shared_ptr<Menu>& menu) {
    if constexpr (requires(typename Menu::PopupPresentation p) { p.verticalPadding; }) {
        menu->set_preferred_size({160, 32});
        auto panel = std::make_shared<Element>(ElementLayout{ElementLayout::Kind::stack, layout::Axis::vertical});
        panel->add(menu);
        ElementTree tree(std::make_shared<ui::PopupHost>(panel));
        tree.set_viewport({200, 200});
        tree.set_background(0x543210);
        tree.update_layout();
        for (const bool dark : {false, true}) {
            Theme{Appearance{.dark = dark, .animations = false}}.apply(*menu);
            require(menu->open(), "The menu did not open");
            auto box = menu->popup().viewport_bounds();
            require(box.y == 34 && box.width == menu->bounds().width && box.height == 96, "The menu lost its place or its width");
            box.y -= 2;
            box.height += 4;
            require(pixel(app, tree, box.x, box.y) == 0x543210 && pixel(app, tree, box.x + 80, box.y + 1.5f) == menu->popup().tokens().background,
                    "The menu lost its frame");
            even_edges(app, tree, box, menu->popup().tokens().background);
            menu->set_popup_tokens(ui::StyleTokens{.background = 0x204060});
            require(pixel(app, tree, box.x + 80, box.y + 1.5f) == 0x204060 && pixel(app, tree, box.x + 80, box.y + 3) == 0x204060,
                    "The frame of a menu kept other colors than its rows");
            Theme{Appearance{.dark = !dark, .animations = false}}.apply(*menu);
            require(!menu->expanded(), "Restyling kept a menu with its old frame");
        }
    }
}

// The same in windows of their own, and for suggestions.
template<class Menu>
void detached_menus(Application& app, const std::shared_ptr<Menu>& menu) {
    if constexpr (requires(typename Menu::PopupPresentation p) { p.verticalPadding; }) {
        const Theme theme{Appearance{.dark = true, .animations = false}};
        auto root = std::make_shared<Element>(ElementLayout{ElementLayout::Kind::stack});
        auto editor = std::make_shared<TextBox>(TextBox::Options{.name = L"City"});
        menu->set_preferred_size({160, 32});
        root->add(menu);
        root->add(editor);
        ElementWindow window(app, L"Menus", 240, 200, root);
        window.show(SW_SHOWNORMAL);
        const auto check = [&](PopupWindow& popup, const ui::List& list) {
            const auto size = popup.composition_target().logical_size();
            even_edges(app, popup.elements(), {0, 0, size.x, size.y}, list.tokens().background);
        };
        theme.apply(*menu);
        require(window.focus_element(*menu) && menu->open(), "The menu did not open");
        check(*menu->popup_window(), menu->popup());
        menu->close();
        ui::ContextMenu commands(L"Commands", ui::Items::strings({L"Cut", L"Copy", L"Paste"}), 34);
        theme.apply(commands);
        require(commands.show(window, {10, 10}), "The context menu did not open");
        check(*commands.popup_window(), commands.list());
        commands.close();
        if constexpr ([](auto& target) { return requires { target.set_measure({}); }; }(commands)) {
            // Large text makes a menu wider and its rows higher.
            const auto size = [&] {
                require(commands.show(window, {10, 10}), "The context menu did not open again");
                const auto row = commands.list().row_bounds(0);
                commands.close();
                return layout::Size{row.width, row.height};
            };
            const auto usual = size();
            commands.set_items(ui::Items::strings({L"Show in the folder that contains it", L"Copy"}));
            const auto wide = size();
            Theme{Appearance{.dark = true, .animations = false, .textScale = 2}}.apply(commands);
            const auto large = size();
            require(usual.width == 200 && usual.height == 34 && wide.width > 210 && wide.height == 34 &&
                    large.width > 1.7f * wide.width && large.height == 52, "A menu did not follow its text");
        }
        std::optional<ui::AutoSuggest::Reply> answer;
        ui::AutoSuggest suggestions(window, editor, [&](std::wstring, ui::AutoSuggest::Reply reply) { answer = std::move(reply); });
        theme.apply(suggestions);
        require(window.focus_element(*editor), "The editor did not take focus");
        editor->replace_selection(L"L");
        for (const auto end = GetTickCount64() + 5000; !answer && GetTickCount64() < end;) {
            MSG message;
            while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) { DispatchMessageW(&message); }
            Sleep(1);
        }
        require(answer.has_value(), "An edit did not ask for suggestions");
        (*answer)({L"London", L"Lodz", L"Lyon"});
        require(suggestions.expanded(), "The suggestions did not open");
        check(*suggestions.popup_window(), suggestions.popup());
    }
}

template<class Field>
void detached_dropdown(Application& app, const std::shared_ptr<Field>& field) {
    if constexpr (requires { typename Field::PopupPresentation; }) {
        auto panel = std::make_shared<Element>(ElementLayout{ElementLayout::Kind::canvas});
        field->set_offset({20, 64});
        field->set_preferred_size({120, 32});
        field->set_selected(1);
        panel->add(field);
        ElementWindow window(app, L"Dropdown motion", 200, 200, panel);
        window.show(SW_SHOWNORMAL);
        UpdateWindow(window.hwnd());
        require(window.focus_element(*field), "The trigger did not take focus");
        enum class Mode { cancel, reduced, contrast, reopen };
        bool acrylic{};
        for (auto mode : {Mode::cancel, Mode::reduced, Mode::contrast, Mode::reopen}) {
            const bool enabled = mode != Mode::reduced;
            Theme{Appearance{.highContrast = mode == Mode::contrast, .animations = enabled}}.apply(*field);
            const auto before = GetTickCount64();
            require(field->open(), "The detached dropdown did not open");
            auto* popup = field->popup_window();
            require(popup && popup->is_open(), "No popup window");
            const auto& canvas = popup->composition_target().canvas();
            const auto layers = popup->composition_target().root().Children();
            constexpr unsigned initialLayers = 1; // The canvas, with no temporary fallback.
            DWM_SYSTEMBACKDROP_TYPE material{};
            const auto backdrop = [&] {
                return SUCCEEDED(DwmGetWindowAttribute(popup->hwnd(), DWMWA_SYSTEMBACKDROP_TYPE,
                                                       &material, sizeof(material))) && material == DWMSBT_TRANSIENTWINDOW;
            };
            if (enabled) { require(!backdrop(), "The full-size acrylic was visible before the rows"); }
            else { acrylic = backdrop(); }
            require(static_cast<bool>(canvas.Clip()) == enabled, "The popup ignored the motion preference");
            if (enabled && GetTickCount64() - before < 100) {
                const auto clip = canvas.Clip();
                require(clip.TryGetAnimationController(L"TopInset") && clip.TryGetAnimationController(L"BottomInset"),
                        "The compositor did not animate both sides of the opening selection");
            }
            Connection reopen;
            if (mode == Mode::reopen) {
                // Reuse the same theme and HWND, then finish the first reveal
                // while the second one still owns the canvas.
                const auto first = canvas.Clip();
                field->close();
                // The app may reopen from an earlier close listener, before
                // the theme receives the notification for this presentation.
                reopen = popup->on_closed([&](auto) { field->open(); });
                require(field->open() && field->popup_window() == popup && canvas.Clip() && canvas.Clip() != first,
                        "Reopening did not replace the earlier reveal");
                const auto current = canvas.Clip();
                if (acrylic) {
                    require(layers.Count() == initialLayers + 1, "The reveal started with an opaque text surface");
                }
                const auto controller = current.TryGetAnimationController(L"TopInset");
                require(controller != nullptr, "Reopening did not animate the split");
                controller.Pause();
                first.StopAnimation(L"TopInset");
                first.StopAnimation(L"BottomInset");
                // Let the compositor drain the previous batch before resuming.
                const auto batch = canvas.Compositor().CreateScopedBatch(composition::CompositionBatchTypes::Animation);
                const auto done = std::make_shared<std::atomic_bool>();
                batch.Completed([done](auto&&, auto&&) { done->store(true); });
                batch.End();
                wait_for([&] { return done->load(); }, "The compositor did not finish the earlier batch");
                require(canvas.Clip() == current, "An earlier opening removed the new clip during its reveal");
                controller.Resume();
            }
            if (mode == Mode::contrast || mode == Mode::reopen) {
                wait_for([&] { return !canvas.Clip(); }, "The popup did not finish its reveal");
                if (acrylic && mode == Mode::reopen) {
                    require(backdrop(), "The popup did not restore acrylic");
                    require(layers.Count() == initialLayers + 1, "The fallback color switched to acrylic in one frame");
                }
                if (mode == Mode::contrast) {
                    require(!backdrop() && layers.Count() == initialLayers, "The contrast theme blended its background");
                }
                COLORREF border{};
                if (SUCCEEDED(DwmGetWindowAttribute(popup->hwnd(), DWMWA_BORDER_COLOR, &border, sizeof(border)))) {
                    require(border != DWMWA_COLOR_NONE, "The dropdown did not restore its window border");
                }
            }
            if (mode == Mode::reopen) {
                const auto openLayers = layers.Count();
                field->close();
                reopen.disconnect();
                require(field->expanded() && canvas.Clip() && layers.Count() == openLayers,
                        "Opening during close kept the previous acrylic layer");
                wait_for([&] { return !canvas.Clip(); }, "The reopened dropdown never finished revealing");
                Theme{Appearance{.dark = true}}.apply(*field);
                require(!field->expanded() && layers.Count() == initialLayers,
                        "Changing the theme left the old acrylic layer behind");
                require(field->open(), "The restyled dropdown did not reopen");
            }
            SendMessageW(window.hwnd(), WM_KEYDOWN, VK_DOWN, 0);
            SendMessageW(window.hwnd(), WM_KEYDOWN, VK_ESCAPE, 0);
            require(!field->expanded() && field->selected() == 1, "Escape during reveal committed a preview");
            require(layers.Count() == initialLayers, "Closing the popup left a backdrop layer behind");
        }

        if (acrylic) {
            // A transparent surface cannot use ClearType. Record what a
            // custom row actually receives on the first and settled paints.
            auto smoothing = std::make_shared<D2D1_TEXT_ANTIALIAS_MODE>();
            field->set_row_renderer([smoothing](ScopedSurfaceDraw& draw, auto&&...) {
                *smoothing = draw.context()->GetTextAntialiasMode();
            });
            require(field->open(), "The text smoothing test did not open");
            const auto first = *smoothing;
            auto* window = field->popup_window();
            wait_for([&] { return !window->composition_target().canvas().Clip(); }, "The split never finished");
            app.update(*window, [&] { window->elements().root().invalidate(); });
            require(first == D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE && *smoothing == first,
                    "Acrylic changed text antialiasing after the split");
            field->close();
        }

        // Replacing only the list painter must leave a complete frame. No
        // callback from the original painter will run to finish a split.
        Theme{Appearance{.dark = true, .animations = true, .accent = 0x734da0}}.apply(*field);
        field->set_popup_renderer([](ScopedSurfaceDraw&, const ui::Control&, ui::State, const ui::StyleTokens&) {});
        require(field->open(), "A custom popup did not open");
        auto* popup = field->popup_window();
        require(!popup->composition_target().canvas().Clip(), "A custom painter left the popup clip pending");
        if (acrylic) {
            DWM_SYSTEMBACKDROP_TYPE type{};
            require(SUCCEEDED(DwmGetWindowAttribute(popup->hwnd(), DWMWA_SYSTEMBACKDROP_TYPE, &type, sizeof(type))) &&
                    type == DWMSBT_TRANSIENTWINDOW, "A custom painter lost the system material");
        }
        field->close();
        field->set_selected(0);
        require(field->open(), "The custom popup did not reopen");
        const auto row = field->popup().viewport_bounds();
        // The keyboard focus stroke covers the first two pixels of the marker.
        const float marker = row.x + winui3::detail::DropdownMetrics::inset + 3;
        require(pixel(app, popup->elements(), marker, row.y + 13) == field->tokens().accent,
                "A custom popup animated the previous selection on reopen");
        field->close();
    }
}

template<class Field>
void detached_edges(Application& app, const std::shared_ptr<Field>& field) {
    if constexpr (requires(typename Field::PopupPresentation p) { p.verticalPadding; }) {
        auto panel = std::make_shared<Element>(ElementLayout{ElementLayout::Kind::canvas});
        field->set_preferred_size({120, 32});
        panel->add(field);
        ElementWindow owner(app, L"Dropdown placement", 220, 200, panel);
        Theme{Appearance{}}.apply(owner);
        owner.show(SW_SHOWNORMAL);
        MONITORINFO monitor{sizeof(monitor)};
        require(GetMonitorInfoW(MonitorFromWindow(owner.hwnd(), MONITOR_DEFAULTTONEAREST), &monitor),
                "Missing work area");
        const auto work = monitor.rcWork;
        RECT outer{};
        require(GetWindowRect(owner.hwnd(), &outer), "Missing owner bounds");
        const int x = (work.left + work.right - (outer.right - outer.left)) / 2;
        const int y = (work.top + work.bottom - (outer.bottom - outer.top)) / 2;
        const auto check = [&](bool top, bool constrained) {
            POINT clientOrigin{};
            require(ClientToScreen(owner.hwnd(), &clientOrigin), "Missing owner client origin");
            const int at = !constrained ? y : top ? work.top - (clientOrigin.y - outer.top) :
                work.bottom - (outer.bottom - outer.top);
            require(SetWindowPos(owner.hwnd(), nullptr, x, at, 0, 0, SWP_NOSIZE | SWP_NOZORDER),
                    "Cannot place the owner");
            const auto client = owner.client_bounds();
            field->set_offset({40, top ? 0.f : client.height - 32});
            const std::size_t row = top ? 2 : 0;
            field->set_selected(row);
            app.update(owner, [] {});
            require(owner.focus_element(*field) && field->open(), "Opening at the client edge");
            auto* popup = field->popup_window();
            RECT popupBounds{};
            require(popup && GetWindowRect(popup->hwnd(), &popupBounds) && GetWindowRect(owner.hwnd(), &outer),
                    "Expected a detached popup");
            const auto size = popup->client_bounds();
            require(std::abs(size.width - 120) <= 1 && std::abs(size.height - 121) <= 1,
                    "The popup should match the field width and give its rows vertical margins");
            require(popupBounds.left >= work.left && popupBounds.top >= work.top &&
                    popupBounds.right <= work.right && popupBounds.bottom <= work.bottom,
                    "The popup escaped the monitor work area");
            if (constrained) {
                require(top ? popupBounds.top == work.top : popupBounds.bottom == work.bottom,
                        "The dropdown should shift to the edge of the work area");
                const auto clip = popup->composition_target().canvas().Clip();
                require(clip && clip.TryGetAnimationController(top ? L"BottomInset" : L"TopInset") &&
                        !clip.TryGetAnimationController(top ? L"TopInset" : L"BottomInset"),
                        "A monitor edge moved the split away from the field");
            } else {
                require(top ? popupBounds.top < outer.top : popupBounds.bottom > outer.bottom,
                        "The app window clipped the dropdown");
                POINT origin{};
                require(ClientToScreen(owner.hwnd(), &origin), "Missing client origin");
                const auto fieldBox = field->viewport_bounds();
                const auto list = field->popup().viewport_bounds();
                const float selectedCenter = popupBounds.top + (list.y + 37 * (row + .5f)) * popup->scale();
                const float triggerCenter = origin.y + (fieldBox.y + fieldBox.height / 2) * owner.scale();
                require(std::abs(selectedCenter - triggerCenter) <= 1.5f, "The opening selection moved off its field");
            }
            field->close();
        };
        for (bool top : {true, false}) {
            check(top, false);
            check(top, true);
        }
    }
}

void switch_drag(Application& app) {
    [&]<class Toggle>(std::shared_ptr<Toggle> box) {
        if constexpr (requires { box->drag_position(); }) {
            using Kind = PointerEvent::Kind;
            const Theme theme{Appearance{.dark = true, .animations = false}};
            theme.apply(*box, winui3::ToggleStyle::toggleSwitch);
            ElementTree tree(box);
            tree.set_viewport({96, 32});
            tree.focus(box.get());
            int changes{};
            auto changed = box->on_change([&](bool) { ++changes; });
            auto send = [&](Kind kind, float x) {
                tree.pointer({kind, {x, 16}, PointerEvent::Button::left});
            };
            send(Kind::down, 30);
            const auto before = pixel(app, tree, 10, 16);
            send(Kind::move, 10);
            require(box->drag_position() == 0 && box->checked() && !changes &&
                    pixel(app, tree, 10, 16) != before,
                    "Drag should move the switch thumb without committing");
            tree.key({VK_ESCAPE, true});
            send(Kind::up, 10);
            require(!box->drag_position() && box->checked() && !changes, "Escape committed a switch drag");
            send(Kind::down, 30);
            send(Kind::move, 10);
            send(Kind::up, -5);
            require(!box->checked() && changes == 1, "A captured drag outside the switch was lost");
            send(Kind::down, 10);
            send(Kind::move, 30);
            send(Kind::up, 10);
            require(!box->checked() && changes == 1, "Dragging back toggled the switch");
            theme.apply(*box);
            send(Kind::down, 10);
            send(Kind::move, 30);
            require(!box->drag_position(), "A checkbox kept the switch gesture");
            send(Kind::up, 30);
        }
    }(std::make_shared<ui::Toggle>(L"Updates", true));
}

void choice_inset(Application&) {
    const Theme theme{Appearance{}};
    auto label = std::make_shared<ui::Button>(L"Download the selected files", [] {});
    auto choice = std::make_shared<ui::Toggle>(std::wstring{label->name()});
    theme.apply(*label);
    theme.apply(*choice);
    ElementTree buttons(label), choices(choice);
    buttons.set_viewport({600, 60});
    choices.set_viewport({600, 60});
    buttons.update_layout();
    choices.update_layout();
    if (label->desired_size().width > 96) {
        // The checkbox starts 28 DIPs in and needs four for the focus stroke.
        require(choice->desired_size().width >= label->desired_size().width + 8,
                "A tight checkbox label collided with the focus stroke");
    }
}

void progress_size(Application&) {
#if __has_include(<composia/Progress.hpp>)
    []<class Progress>(std::shared_ptr<Progress> bar) {
        if constexpr (requires { bar->set_label_measure({}); }) {
            auto stack = std::make_shared<Element>(ElementLayout{ElementLayout::Kind::stack});
            stack->add(bar);
            ElementTree tree(stack);
            tree.set_viewport({200, 100});
            Theme theme{Appearance{}};
            theme.apply(*bar, winui3::ProgressStyle::ring);
            tree.update_layout();
            require(bar->bounds().height >= 32, "A default ring was too small to see");
            theme.apply(*bar);
            tree.update_layout();
            require(bar->bounds().height == 4, "The bar retained a ring's height");
        }
    }(std::make_shared<ui::Progress>(L"Copy", 0, 100, 50));
#endif
}

void disabled_rich_text(Application& app) {
    [&]<class Options>(Options options) {
        if constexpr (requires { options.richText; }) {
            options.richText = true;
            auto box = std::make_shared<TextBox>(options);
            box->set_rtf(R"({\rtf1\ansi{\colortbl;\red255\green0\blue0;}\cf1\fs36\b WWW})");
            Theme{Appearance{.dark = true}}.apply(*box);
            box->set_enabled(false);
            ElementTree tree(box);
            tree.set_viewport({170, 52});
            const auto ink = pixel(app, tree, 7, 6, 96, 85, 39);
            require((ink >> 16) > (ink & 255) + 30 && (ink >> 16) < 250,
                    "Disabled rich text should retain its color at reduced opacity");
            Theme{Appearance{.highContrast = true, .colors = {.grayText = 0x00ff00}}}.apply(*box);
            const auto rich = pixel(app, tree, 7, 6, 96, 85, 39);
            require((rich >> 16) > (rich & 255) + 30, "Disabled rich content became a single color mask");
        }
    }(TextBox::Options{.name = L"Preview"});
}

void dropdown_width(Application&) {
    []<class Field>(std::shared_ptr<Field> field) {
        if constexpr (requires { field->set_label_measure({}); }) {
            auto stack = std::make_shared<Element>(ElementLayout{.kind = ElementLayout::Kind::stack,
                                                                 .crossAlign = layout::Align::start});
            stack->add(field);
            ElementTree tree(stack);
            tree.set_viewport({800, 100});
            field->set_preferred_size({});
            const auto width = [&] {
                tree.update_layout();
                return field->bounds().width;
            };
            Theme{Appearance{}}.apply(*field);
            require(width() == 64, "An empty dropdown lost its minimum width");
            field->set_name(L"Choose the document typography");
            const auto placeholder = width();
            require(placeholder > 200, "The dropdown clipped its placeholder");
            field->set_selected(0);
            require(width() == 64, "The hidden name widened the selected field");
            field->set_selected(1);
            const auto selected = width();
            require(selected > 120 && selected < placeholder, "The dropdown ignored its new selection");
            field->set_selected({});
            require(width() == placeholder, "Clearing the selection did not restore the placeholder");
            Theme{Appearance{.textScale = 2.25f}}.apply(*field);
            const auto scaled = width();
            require(scaled > placeholder, "The placeholder ignored the Windows text size");
            field->set_selected(1);
            require(width() > selected && width() < scaled, "The selection did not scale with the text");
            field->set_items(ui::Items::strings({L"New"}));
            require(width() == scaled, "Replacing the items left a stale dropdown width");
            tree.set_viewport({100, 100});
            require(width() == 100, "The dropdown exceeded its available width");
        }
    }(std::make_shared<ui::Dropdown>(L"", ui::Items::strings({L"I", L"Page orientation"})));
}

void picker_scale(Application&) {
    []<class Field>(std::shared_ptr<Field> picker) {
        if constexpr (requires { typename Field::PopupPresentation; }) {
            auto stack = std::make_shared<Element>(ElementLayout{ElementLayout::Kind::stack});
            stack->add(picker);
            ElementTree tree(std::make_shared<ui::PopupHost>(stack));
            tree.set_viewport({450, 400});
            picker->set_preferred_size({120, 32});
            picker->set_selected(0);
            for (float scale : {2.f, 2.25f, 1.f}) {
                Theme{Appearance{.animations = false, .textScale = scale}}.apply(*picker);
                tree.update_layout();
                require(picker->desired_size().width == 120, "The accessible name widened a dropdown");
                require(picker->bounds().height >= 19 * scale + 11, "Scaled dropdown clipped its label");
                require(picker->open(), "Scaled dropdown did not open");
                const auto row = picker->popup().row_bounds(0);
                require(row.height >= 19 * scale + 17 && (scale != 1 || row.height == 37),
                        "Scaled dropdown clipped its rows or changed the default height");
                picker->close();
            }
        }
    }(std::make_shared<ui::Dropdown>(L"Choose the document typography", ui::Items::strings({L"gyp", L"Large"})));
}

void keyboard_focus(Application& app) {
    const Theme theme{Appearance{.animations = false}};
    auto check = [&](const auto& view) {
        ElementWindow window(app, L"Focus", 200, 100, view);
        theme.apply(window);
        auto& tree = window.elements();
        tree.set_viewport({180, 96});
        const auto idle = pixel(app, tree, 70, 1);
        tree.focus(view.get());
        SendMessageW(window.hwnd(), WM_KEYDOWN, VK_SHIFT, 0);
        require(view->focus_visible() && pixel(app, tree, 70, 1) != idle,
                "Keyboard focus is invisible on a scroll view or unselected list");
        if constexpr (requires { view->set_overlay_renderer({}); }) {
            if (view->scroll_limit() == 0) { return; }
            view->set_scrollbar(false);
            require(pixel(app, tree, 70, 1) != idle, "Hiding the scrollbar hid the focus ring");
            view->set_scrollbar(true);
            tree.set_viewport({180, 400});
            require(pixel(app, tree, 70, 1) != idle && view->scroll_limit() == 0,
                    "The focus ring disappeared when the content fit");
            tree.focus(nullptr);
            require(pixel(app, tree, 70, 1) == idle, "The scroll view kept its focus ring after losing focus");
        }
    };
    auto view = std::make_shared<ui::ScrollView>(L"Messages");
    const auto opaque = [] {
        return std::make_shared<Panel>([](ScopedSurfaceDraw& draw, layout::Size size) {
            draw.context()->FillRectangle({0, 0, size.width, size.height}, draw.solid_brush(0x404040));
        });
    };
    auto content = opaque();
    content->set_preferred_size({180, 300});
    view->set_content(content);
    check(view);
    check(std::make_shared<ui::List>(L"Empty", ui::Items::strings({})));
    check(std::make_shared<ui::List>(L"Files", ui::Items::strings({L"London"})));
    // An app can fill the rows with opaque content. The ring of the current row goes above it.
    auto items = ui::Items::strings({L"London", L"Paris"});
    items.content = [opaque](std::size_t) { return opaque(); };
    [&](const auto& list) {
        ElementWindow window(app, L"Rows", 200, 100, list);
        theme.apply(window);
        auto& tree = window.elements();
        tree.set_viewport({180, 96});
        tree.focus(list.get());
        SendMessageW(window.hwnd(), WM_KEYDOWN, VK_HOME, 0);
        require(list->focus_visible() && list->current() == 0, "The first row did not become current");
        if constexpr (requires { list->set_row_renderer({}, {}); }) {
            require(pixel(app, tree, 70, 3) == theme.tokens().focus && pixel(app, tree, 70, 16) == 0x404040,
                    "The content of a row hid its focus ring");
            SendMessageW(window.hwnd(), WM_KEYDOWN, VK_DOWN, 0);
            require(pixel(app, tree, 70, 3) == 0x404040 && pixel(app, tree, 70, 35) == theme.tokens().focus,
                    "The focus ring did not follow the current row");
        }
        list->set_items(ui::Items::strings({L"London"}));
        SendMessageW(window.hwnd(), WM_KEYDOWN, VK_HOME, 0);
        require(pixel(app, tree, 70, 3) == theme.tokens().focus, "A row without content lost its focus ring");
        // A dropdown that opens shows its rows only in the opened part.
        const auto reveal = std::make_shared<winui3::detail::Reveal>();
        winui3::detail::set_rows(*list, winui3::detail::rows(*list, theme, true, {}, reveal));
        require(pixel(app, tree, 70, 3) == theme.tokens().focus, "A dropdown's row has no focus ring");
        reveal->top = 16;
        require(pixel(app, tree, 70, 3) != theme.tokens().focus && pixel(app, tree, 70, 29) == theme.tokens().focus,
                "The focus ring showed outside the opened part of a dropdown");
    }(std::make_shared<ui::List>(L"Cities", items, 32.f, 96.f));
}

void child_window(Application& app) {
    ElementWindow owner(app, L"Owner", 240, 160, std::make_shared<Element>());
    auto button = std::make_shared<ui::Button>(L"Apply", [] {});
    ElementWindow pane(app, L"Settings", 160, 80, button, owner.hwnd());
    Theme dark{Appearance{.dark = true}};
    dark.apply(pane);
    require(button->tokens().background == dark.tokens().background && !pane.top_level(),
            "The child window did not receive the theme");
}

void whole_tree(Application& app) {
#if __has_include(<composia/Text.hpp>)
    Text heading(L"Files", Text::Style{.wrap = true});
    Theme contrast{Appearance{.highContrast = true, .textScale = 1.5f,
                              .colors = {.windowText = 0x114477, .buttonText = 0x880011}}};
    contrast.apply(heading, winui3::TextStyle::title);
    require(heading.style().foreground == 0x114477 && heading.style().fontSize == 42 && heading.style().wrap,
            "Title did not keep the window text color, scale or wrapping");
#endif
    auto panel = std::make_shared<Element>(ElementLayout{ElementLayout::Kind::stack});
    auto view = std::make_shared<ui::ScrollView>(L"Settings");
    view->set_content(panel);
    auto button = std::make_shared<ui::Button>(L"Save", [] {});
    button->set_preferred_size({132, 42});
    panel->add(button);
    auto slider = std::make_shared<ui::Slider>(L"Gain", 0, 10, 6);
    panel->add(slider);
    ElementTree tree(view);
    tree.set_viewport({180, 160});
    Theme{Appearance{.dark = true}}.apply_tree(*view);
    const auto dark = pixel(app, tree, 10, 16);
    app.graphics().recreate();
    require(pixel(app, tree, 10, 16) == dark, "Device replacement changed the control surface");
    Theme{Appearance{}}.apply_tree(*view);
    require(pixel(app, tree, 10, 16) != dark && slider->value() == 6 && button->bounds().height == 42,
            "Restyling lost application layout or range state");
}
}

int main(int argc, char** argv) try {
    const std::string_view mode = argc > 1 ? argv[1] : "";
    Application app{mode == "--warp"};
    if (mode == "--desktop") {
        detached_dropdown(app, std::make_shared<ui::Dropdown>(L"Theme", ui::Items::strings({L"Light", L"Dark", L"Custom"})));
        detached_edges(app, std::make_shared<ui::Dropdown>(L"Theme", ui::Items::strings({L"Light", L"Dark", L"Custom"})));
        detached_menus(app, std::make_shared<ui::Menu>(L"Insert", ui::Items::strings({L"Table", L"Picture", L"Link"})));
        app.close();
        return 0;
    }
    motion();
    motion_lifetime();
    buttons(app);
    hosted_menu(app, std::make_shared<ui::Menu>(L"Insert", ui::Items::strings({L"Table", L"Picture", L"Link"})));
    choices(app);
    ranges(app);
    editing(app);
    scrollbars(app);
    rows(app);
    popups(app);
    switch_drag(app);
    choice_inset(app);
    progress_size(app);
    disabled_rich_text(app);
    dropdown_width(app);
    picker_scale(app);
    keyboard_focus(app);
    child_window(app);
    whole_tree(app);
    app.close();
    return 0;
} catch (const winrt::hresult_error& error) {
    std::wcerr << error.message().c_str() << L'\n';
    return 1;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
