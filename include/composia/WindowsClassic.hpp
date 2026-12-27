#pragma once

#include <composia/Control.hpp>
#include <optional>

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

namespace composia::windowsclassic {

// Windows Classic roles in 0xRRGGBB. The dialog face and editable window
// have different foreground/background pairs. Light is the Windows 2000
// standard scheme. Dark keeps the relief with a darker custom palette.
struct ColorScheme {
    std::uint32_t background{0xd4d0c8}, foreground{0x000000};
    std::uint32_t window{0xffffff}, windowText{0x000000};
    std::uint32_t highlight{0x0a246a}, highlightText{0xffffff};
    std::uint32_t highlight3d{0xffffff}, light3d{0xe3e3e3};
    std::uint32_t shadow{0x808080}, darkShadow{0x404040};
    std::uint32_t grayText{0x808080}, hotlight{0x000080};

    [[nodiscard]] static ColorScheme light() noexcept { return {}; }
    [[nodiscard]] static ColorScheme dark() noexcept;
};

enum class ButtonStyle { standard, defaultButton, flat, link };
enum class ToggleStyle { checkBox, toggleSwitch };
enum class ProgressStyle { bar, ring };
enum class TextStyle { body, muted, label, title, headline };

// A snapshot of the UI thread's appearance. Renderers retain their own values.
// System contrast colors take precedence over a custom palette.
class Theme {
public:
    explicit Theme(const Appearance& = Appearance::current(), std::optional<ColorScheme> = {});
    [[nodiscard]] const ColorScheme& colors() const noexcept { return colors_; }
    [[nodiscard]] const controls::StyleTokens& tokens() const noexcept { return tokens_; }
    [[nodiscard]] bool dark() const noexcept { return dark_; }
    [[nodiscard]] bool high_contrast() const noexcept { return contrast_; }
    [[nodiscard]] bool animations() const noexcept { return animations_; }

    // Apply variants after styling the window. Style controls added later as you create them.
    void apply(ElementWindow&) const;
    void apply_tree(Element&) const;
    void apply(controls::Button&, ButtonStyle = ButtonStyle::standard) const;
    void apply(controls::Toggle&, ToggleStyle = ToggleStyle::checkBox) const;
    void apply(controls::RadioGroup&) const;
    void apply(controls::Slider&) const;
    void apply(controls::Splitter&) const;
    void apply(controls::Progress&, ProgressStyle = ProgressStyle::bar) const;
    void apply(TextBox&) const;
    void apply(controls::ScrollView&) const;
    void apply(controls::List&) const;
    void apply(controls::Picker&) const;
    void apply(controls::ContextMenu&) const;
    void apply(controls::AutoSuggest&) const;
    void apply(Text&, TextStyle = TextStyle::body) const;

private:
    ColorScheme colors_;
    controls::StyleTokens tokens_;
    bool dark_, contrast_, animations_;
};

} // namespace composia::windowsclassic
