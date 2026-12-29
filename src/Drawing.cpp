#include "Drawing.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace composia::windowsclassic::detail {

void Label::prepare(IDWriteFactory7* factory, std::wstring_view text, float fontSize, DWRITE_TEXT_ALIGNMENT alignment) {
    if (!layout_ || text_ != text || size_ != fontSize) {
        TextLayout next(factory, text, fontSize, weight_, font_family());
        auto* layout = next.layout().get();
        THROW_IF_FAILED(layout->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP));
        THROW_IF_FAILED(layout->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER));
        THROW_IF_FAILED(layout->SetTextAlignment(alignment));
        wil::com_ptr<IDWriteInlineObject> ellipsis;
        THROW_IF_FAILED(factory->CreateEllipsisTrimmingSign(layout, ellipsis.put()));
        const DWRITE_TRIMMING trimming{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
        THROW_IF_FAILED(layout->SetTrimming(&trimming, ellipsis.get()));
        text_ = text;
        size_ = fontSize;
        layout_ = std::move(next);
    }
}

layout::Size Label::measure(std::wstring_view text, float fontSize, DWRITE_TEXT_ALIGNMENT alignment) {
    if (text.empty()) { return {}; }
    if (!layout_ || text_ != text || size_ != fontSize) {
        wil::com_ptr<IDWriteFactory7> factory;
        THROW_IF_FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory7),
            reinterpret_cast<IUnknown**>(factory.put())));
        prepare(factory.get(), text, fontSize, alignment);
    }
    // Measure from the origin. Centering in an unbounded slot rounds away
    // fractional advances and can trim the last glyph at the requested width.
    auto* layout = layout_->layout().get();
    THROW_IF_FAILED(layout->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING));
    THROW_IF_FAILED(layout->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR));
    constexpr float limit = std::numeric_limits<float>::max();
    layout_->resize(limit, limit);
    const auto m = layout_->metrics();
    return {std::ceil(m.widthIncludingTrailingWhitespace), std::ceil(m.height)};
}

std::shared_ptr<Label> Label::attach(controls::Control& control, float fontSize, float inset, float minHeight,
                                     DWRITE_TEXT_ALIGNMENT alignment, float minWidth) {
    auto label = std::make_shared<Label>();
    control.set_label_measure([label, fontSize, inset, minHeight, alignment, minWidth](std::wstring_view text) {
        if (text.empty()) { return layout::Size{std::max(minWidth, inset), minHeight}; }
        const auto size = label->measure(text, fontSize, alignment);
        return layout::Size{std::max(minWidth, size.width + inset), std::max(minHeight, size.height + 6)};
    });
    return label;
}

void Label::paint(ScopedSurfaceDraw& draw, std::wstring_view text, float fontSize, Rect r, Brush ink,
                  DWRITE_TEXT_ALIGNMENT alignment) {
    if (text.empty() || r.width <= 0 || r.height <= 0) { return; }
    prepare(draw.text_factory().get(), text, fontSize, alignment);
    auto* layout = layout_->layout().get();
    if (layout->GetTextAlignment() != alignment) { THROW_IF_FAILED(layout->SetTextAlignment(alignment)); }
    if (layout->GetParagraphAlignment() != DWRITE_PARAGRAPH_ALIGNMENT_CENTER) {
        THROW_IF_FAILED(layout->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER));
    }
    layout_->resize(r.width, r.height);
    auto* dc = draw.context().get();
    dc->PushAxisAlignedClip({r.x, r.y, r.x + r.width, r.y + r.height}, D2D1_ANTIALIAS_MODE_ALIASED);
    dc->DrawTextLayout({r.x, r.y}, layout_->layout().get(), ink, D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
    dc->PopAxisAlignedClip();
}

Paint::Paint(ScopedSurfaceDraw& surface, const StyleTokens& tokens, State s, const ColorScheme& scheme, bool hc)
    : draw(surface), t(tokens), state(s), colors(scheme), contrast(hc), previous(draw.context()->GetAntialiasMode()) {
    draw.context()->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
}

Paint::~Paint() { draw.context()->SetAntialiasMode(previous); }

void Paint::fill(Rect r, Brush ink) const {
    if (r.width > 0 && r.height > 0) {
        draw.context()->FillRectangle({r.x, r.y, r.x + r.width, r.y + r.height}, ink);
    }
}

void Paint::edge(Rect r, std::uint32_t topLeft, std::uint32_t bottomRight) const {
    if (r.width < 2 || r.height < 2) { return; }
    auto a = brush(topLeft), b = brush(bottomRight);
    fill({r.x, r.y, r.width - 1, 1}, a);
    fill({r.x, r.y + 1, 1, r.height - 2}, a);
    fill({r.x + r.width - 1, r.y, 1, r.height - 1}, b);
    fill({r.x, r.y + r.height - 1, r.width, 1}, b);
}

void Paint::raised(Rect r, bool pressed) const {
    fill(r, brush(contrast && pressed ? t.accent : colors.background));
    if (contrast) {
        outline(r, state.disabled ? t.disabled : colors.foreground);
    } else if (pressed) {
        outline(r, colors.shadow);
    } else {
        edge(r, colors.highlight3d, colors.darkShadow);
        edge(inset(r, 1), colors.background, colors.shadow);
    }
}

void Paint::sunken(Rect r, bool disabled) const {
    fill(r, brush(disabled ? colors.background : colors.window));
    if (contrast) {
        outline(r, disabled ? t.disabled : colors.windowText);
    } else {
        edge(r, colors.shadow, colors.highlight3d);
        edge(inset(r, 1), colors.darkShadow, colors.background);
    }
}

wil::com_ptr<ID2D1StrokeStyle> Paint::dashes(float length, float gap) const {
    wil::com_ptr<ID2D1Factory> factory;
    draw.context()->GetFactory(factory.put());
    const auto style = D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT,
        D2D1_LINE_JOIN_MITER, 1, D2D1_DASH_STYLE_CUSTOM);
    const float dots[]{length, gap};
    wil::com_ptr<ID2D1StrokeStyle> stroke;
    THROW_IF_FAILED(factory->CreateStrokeStyle(style, dots, 2, stroke.put()));
    return stroke;
}

void Paint::focus(Rect r, std::uint32_t ink) const {
    if (!state.focusVisible || state.disabled || r.width < 2 || r.height < 2) { return; }
    auto* dc = draw.context().get();
    const auto stroke = dashes(1, 1);
    const auto color = brush(ink);
    for (float y : {r.y + .5f, r.y + r.height - .5f}) {
        dc->DrawLine({r.x, y}, {r.x + r.width, y}, color, 1, stroke.get());
    }
    for (float x : {r.x + .5f, r.x + r.width - .5f}) {
        dc->DrawLine({x, r.y}, {x, r.y + r.height}, color, 1, stroke.get());
    }
}

Brush Paint::disabled_shadow() const {
    // Compare the face's Rec. 709 luma to mid-gray, including tinted palettes.
    const auto face = colors.background;
    const auto luma = 2126 * (face >> 16) + 7152 * ((face >> 8) & 255) + 722 * (face & 255);
    return brush(luma < 128 * 10000 ? colors.darkShadow : colors.highlight3d);
}

void Paint::caption(Label& label, std::wstring_view text, Rect r, std::uint32_t ink,
                    DWRITE_TEXT_ALIGNMENT alignment) const {
    if (state.disabled && !contrast) {
        label.paint(draw, text, t.fontSize, {r.x + 1, r.y + 1, r.width, r.height}, disabled_shadow(), alignment);
    }
    label.paint(draw, text, t.fontSize, r, brush(state.disabled ? t.disabled : ink), alignment);
}

// Classic seven-column check. Integer steps keep the diagonal solid at 96 DPI.
void Paint::check(float x, float y, Brush ink) const {
    for (int i = 0; i < 7; ++i) {
        fill({x + i, y + 4 - std::abs(i - 2), 1, 3}, ink);
    }
}

} // namespace composia::windowsclassic::detail
