#include <composia/WinUI3.hpp>

int main() {
    composia::controls::Button button{L"Save", [] {}};
    const composia::winui3::Theme theme{composia::Appearance{.dark = true}};
    theme.apply(button, composia::winui3::ButtonStyle::accent);
    return button.tokens() == theme.tokens() ? 0 : 1;
}
