#include <composia/WinUI3.hpp>
#include <winrt/Windows.UI.ViewManagement.h>

namespace composia::winui3 {
namespace {
// WinUI uses a shade of the Windows accent. A supplied custom accent has no system ramp.
std::uint32_t accent(const Appearance& a) {
    using namespace winrt::Windows::UI::ViewManagement;
    auto rgb = [](winrt::Windows::UI::Color c) -> std::uint32_t { return (c.R << 16) | (c.G << 8) | c.B; };
    try {
        UISettings settings;
        if (rgb(settings.GetColorValue(UIColorType::Accent)) == a.accent) {
            return rgb(settings.GetColorValue(a.dark ? UIColorType::AccentLight2 : UIColorType::AccentDark1));
        }
    } catch (const winrt::hresult_error&) {
        // UISettings needs COM. Keep the supplied color without a dispatcher or apartment.
    }
    if (a.accent == 0x0078d4) { return a.dark ? 0x60cdff : 0x0067c0; }
    return a.accent;
}
}

Theme::Theme(const Appearance& appearance)
    : dark_(appearance.dark), contrast_(appearance.highContrast), animations_(appearance.animations) {
    windowText_ = appearance.colors.windowText;
    auto a = appearance;
    if (!contrast_) { a.accent = accent(a); }
    tokens_ = controls::StyleTokens::from(a);
    if (contrast_) { window_ = a.colors.window; return; }
    window_ = tokens_.background = dark_ ? 0x202020 : 0xf3f3f3;
    tokens_.foreground = dark_ ? 0xffffff : 0x1a1a1a;
    tokens_.disabled = dark_ ? 0x878787 : 0x9e9e9e;
    tokens_.hover = dark_ ? 0x323232 : 0xf8f8f8;
    tokens_.pressed = dark_ ? 0x272727 : 0xf5f5f5;
    tokens_.border = dark_ ? 0x9a9a9a : 0x868686;
}

} // namespace composia::winui3
