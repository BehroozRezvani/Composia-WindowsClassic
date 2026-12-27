#include "Drawing.hpp"
#include <composia/ElementAccessibility.hpp>
#include <algorithm>
#include <cmath>

namespace composia::windowsclassic {
namespace {
using namespace detail;

Rect along(bool vertical, float start, float center, float length, float thickness) {
    return vertical ? Rect{center - thickness / 2, start, thickness, length}
                    : Rect{start, center - thickness / 2, length, thickness};
}
}

void Theme::apply(controls::Slider& slider) const {
    slider.set_tokens(tokens_);
    slider.set_label_measure([](std::wstring_view) { return layout::Size{24, 24}; });
    slider.set_renderer([vertical = slider.axis() == layout::Axis::vertical, colors = colors_, contrast = contrast_]
        (ScopedSurfaceDraw& draw, const controls::Control& c, State s, const StyleTokens& t) {
        const Paint p{draw, t, s, colors, contrast};
        const auto r = bounds(c);
        const auto& range = std::get<ElementAccessibility::RangeValue>(c.accessibility()->value);
        const double span = range.maximum - range.minimum;
        const float value = span > 0 ? float((range.value - range.minimum) / span) : 0;
        const float length = vertical ? r.height : r.width;
        const float center = std::floor((vertical ? r.width : r.height) / 2);
        const float margin = std::min(length / 2, 7.f);
        const float at = std::clamp((vertical ? 1 - value : value) * length, margin, length - margin);
        // Both halves of a trackbar use the same sunken rail.
        const auto rail = along(vertical, 3, center, length - 6, 4);
        p.edge(rail, colors.shadow, colors.highlight3d);
        p.edge(inset(rail, 1), colors.darkShadow, colors.background);
        const auto thumb = along(vertical, std::floor(at) - 5, center, 11, 20);
        p.raised(thumb);
        if (s.disabled || s.pressed) {
            p.fill(inset(thumb, 2), p.brush(s.disabled ? t.disabled : contrast ? t.accent : colors.light3d));
        }
        p.focus(r, t.foreground);
    });
}

void Theme::apply(controls::Splitter& splitter) const {
    splitter.set_tokens(tokens_);
    splitter.set_renderer([vertical = splitter.axis() == layout::Axis::horizontal, colors = colors_, contrast = contrast_]
        (ScopedSurfaceDraw& draw, const controls::Control& c, State s, const StyleTokens& t) {
        const Paint p{draw, t, s, colors, contrast};
        const auto r = bounds(c);
        const bool down = s.pressed && !s.disabled;
        const float length = vertical ? r.height : r.width;
        const float center = (vertical ? r.width : r.height) / 2;
        p.fill(r, p.brush(t.background));
        p.fill(along(vertical, 0, center - .5f, length, 1), p.brush(down ? colors.highlight3d : colors.shadow));
        p.fill(along(vertical, 0, center + .5f, length, 1), p.brush(down ? colors.shadow : colors.highlight3d));
        if (down && contrast) { p.fill(r, p.brush(t.accent)); }
        p.focus(r, down && contrast ? t.accentForeground : t.foreground);
    });
}

} // namespace composia::windowsclassic
