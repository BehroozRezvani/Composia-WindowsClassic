#include <composia/WindowsClassic.hpp>

int main() {
    composia::controls::Button button{L"Save", [] {}};
    const composia::windowsclassic::Theme theme{composia::Appearance{.dark = true}};
    theme.apply(button);
    return button.tokens() == theme.tokens() ? 0 : 1;
}
