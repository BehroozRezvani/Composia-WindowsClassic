#include <composia/WindowsClassic.hpp>

namespace composia::windowsclassic {

ColorScheme ColorScheme::dark() noexcept {
    return {
        0x363636, 0xf2f2f2, 0x181818, 0xffffff,
        0x174888, 0xffffff, 0x858585, 0x555555,
        0x202020, 0x080808, 0xababab, 0x91caff
    };
}

Theme::Theme(const Appearance& a, std::optional<ColorScheme> scheme)
    : colors_(scheme.value_or(a.dark ? ColorScheme::dark() : ColorScheme::light())),
      tokens_(controls::StyleTokens::from(a)), dark_(a.dark), contrast_(a.highContrast),
      animations_(a.animations && !a.highContrast) {
    if (contrast_) {
        const auto& c = a.colors;
        colors_ = {c.buttonFace, c.buttonText, c.window, c.windowText,
                   c.highlight, c.highlightText, c.buttonText, c.buttonFace,
                   c.buttonText, c.buttonText, c.grayText, c.hotlight};
    }
    tokens_.fontSize = 11 * a.textScale;
    tokens_.radius = 0;
    tokens_.padding = 4;
    tokens_.background = colors_.background;
    tokens_.foreground = colors_.foreground;
    tokens_.accent = colors_.highlight;
    tokens_.accentForeground = colors_.highlightText;
    tokens_.border = colors_.shadow;
    tokens_.disabled = colors_.grayText;
    tokens_.focus = colors_.foreground;
    tokens_.hover = tokens_.pressed = colors_.background;
}

} // namespace composia::windowsclassic
