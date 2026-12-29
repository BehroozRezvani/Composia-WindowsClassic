#pragma once

#include <composia/WindowsClassic.hpp>
#include <composia/ScopedSurfaceDraw.hpp>
#include <composia/TextLayout.hpp>

namespace composia::windowsclassic::detail {

using Brush = ID2D1SolidColorBrush*;
using controls::State;
using controls::StyleTokens;
using layout::Rect;

inline constexpr const wchar_t* font_family() noexcept { return L"Tahoma"; }

inline Rect inset(Rect r, float d) {
    return {r.x + d, r.y + d, r.width - 2 * d, r.height - 2 * d};
}

// Each renderer retains only the shaped text. Brushes belong to the current draw.
class Label {
public:
    Label(DWRITE_FONT_WEIGHT weight = DWRITE_FONT_WEIGHT_NORMAL) : weight_(weight) {}
    [[nodiscard]] float width() const { return layout_ ? layout_->metrics().width : 0; }
    [[nodiscard]] layout::Size measure(std::wstring_view, float fontSize, DWRITE_TEXT_ALIGNMENT = DWRITE_TEXT_ALIGNMENT_LEADING);
    // A pressable shares one shaped label between measurement and painting.
    static std::shared_ptr<Label> attach(controls::Control&, float fontSize, float inset, float minHeight,
                                         DWRITE_TEXT_ALIGNMENT = DWRITE_TEXT_ALIGNMENT_LEADING, float minWidth = 0);
    void paint(ScopedSurfaceDraw&, std::wstring_view, float fontSize, Rect, Brush,
               DWRITE_TEXT_ALIGNMENT = DWRITE_TEXT_ALIGNMENT_LEADING);
private:
    void prepare(IDWriteFactory7*, std::wstring_view, float, DWRITE_TEXT_ALIGNMENT);
    std::wstring text_;
    float size_{};
    DWRITE_FONT_WEIGHT weight_;
    std::optional<TextLayout> layout_;
};

struct Paint {
    ScopedSurfaceDraw& draw;
    const StyleTokens& t;
    State state;
    const ColorScheme& colors;
    bool contrast;

    // Keep one-DIP edges sharp even when the layout or scale is fractional.
    D2D1_ANTIALIAS_MODE previous;

    Paint(ScopedSurfaceDraw&, const StyleTokens&, State, const ColorScheme&, bool contrast);
    ~Paint();
    Paint(const Paint&) = delete;
    Paint& operator=(const Paint&) = delete;

    Brush brush(std::uint32_t color) const { return draw.solid_brush(color); }
    Brush disabled_shadow() const;
    wil::com_ptr<ID2D1StrokeStyle> dashes(float length, float gap) const;
    void fill(Rect, Brush) const;
    void edge(Rect, std::uint32_t topLeft, std::uint32_t bottomRight) const;
    void outline(Rect r, std::uint32_t color) const { edge(r, color, color); }
    void raised(Rect, bool pressed = false) const;
    void sunken(Rect, bool disabled = false) const;
    void focus(Rect, std::uint32_t ink) const;
    void caption(Label&, std::wstring_view, Rect, std::uint32_t ink,
                 DWRITE_TEXT_ALIGNMENT = DWRITE_TEXT_ALIGNMENT_LEADING) const;
    void check(float x, float y, Brush) const;
};

inline Rect bounds(const Element& element) {
    const auto b = element.bounds();
    return {0, 0, b.width, b.height};
}

} // namespace composia::windowsclassic::detail
