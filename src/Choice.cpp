#include "Drawing.hpp"
#include <algorithm>
#include <cmath>

namespace composia::windowsclassic {
namespace {
using namespace detail;
enum class Choice { box, radio, track };

void radio(const Paint& p, float y, bool checked, bool pressed) {
    // Offset the shadow layers toward the light source for a recessed button.
    auto circle = [&](float diameter, std::uint32_t color, float offset = 0) {
        p.draw.context()->FillEllipse({{6.5f + offset, y + 6.5f + offset}, diameter / 2, diameter / 2}, p.brush(color));
    };
    const auto& c = p.colors;
    const auto ink = p.state.disabled ? p.t.disabled : pressed ? p.t.foreground : c.windowText;
    if (p.contrast) {
        circle(13, ink);
    } else {
        circle(13, c.highlight3d);
        circle(12, c.shadow, -.5f);
        circle(11, c.background);
        circle(10, c.darkShadow, -.5f);
    }
    circle(9, pressed || p.state.disabled ? c.background : c.window);
    if (checked) { circle(5, ink); }
}

void choice(controls::Control& control, const Theme& theme, Choice kind) {
    const float left = kind == Choice::track ? 34.f : 17.f;
    auto label = Label::attach(control, theme.tokens().fontSize, left + 3, 17);
    control.set_renderer([kind, left, colors = theme.colors(), contrast = theme.high_contrast(), label]
        (ScopedSurfaceDraw& draw, const controls::Control& c, State s, const StyleTokens& t) {
        const Paint p{draw, t, s, colors, contrast};
        const auto r = bounds(c);
        const float y = std::floor((r.height - 13) / 2);
        const bool down = s.pressed && !s.disabled;
        if (kind == Choice::track) {
            const auto drag = static_cast<const controls::Toggle&>(c).drag_position();
            // Follow the pointer while captured, then snap to the committed state.
            const float amount = drag.value_or(s.selected ? 1.f : 0.f);
            p.sunken({0, y - 1, 30, 15}, s.disabled);
            if (amount >= .5f) { p.fill({2, y + 1, 26, 11}, p.brush(s.disabled ? t.disabled : t.accent)); }
            p.raised({2 + std::round(15 * amount), y + 1, 11, 11});
        } else if (kind == Choice::radio) {
            radio(p, y, s.selected, down);
        } else {
            p.sunken({0, y, 13, 13}, s.disabled);
            if (down) { p.fill({2, y + 2, 9, 9}, p.brush(colors.background)); }
            if (s.selected) { p.check(3, y + 3, p.brush(s.disabled ? t.disabled : down ? t.foreground : colors.windowText)); }
        }
        if (c.name().empty()) {
            p.focus(r, t.foreground);
        } else {
            p.caption(*label, c.name(), {left, 0, r.width - left - 3, r.height}, t.foreground);
            const float height = std::min(r.height, std::ceil(t.fontSize * 1.25f) + 2);
            p.focus({left - 2, std::floor((r.height - height) / 2),
                     std::min(r.width - left + 2, std::ceil(label->width()) + 4), height}, t.foreground);
        }
    });
}
}

void Theme::apply(controls::Toggle& toggle, ToggleStyle style) const {
    const bool track = style == ToggleStyle::toggleSwitch;
    auto t = tokens_;
    if (track && dark_ && !contrast_) { t.accent = colors_.hotlight; }
    toggle.set_tokens(t);
    toggle.set_drag_travel(track ? 15.f : 0.f);
    choice(toggle, *this, track ? Choice::track : Choice::box);
}

void Theme::apply(controls::RadioGroup& group) const {
    group.set_tokens(tokens_);
    for (std::size_t i = 0; i < group.children().size(); ++i) {
        choice(group.option(i), *this, Choice::radio);
    }
}
} // namespace composia::windowsclassic
