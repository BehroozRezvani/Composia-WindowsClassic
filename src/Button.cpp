#include "Drawing.hpp"
#include <algorithm>
#include <cmath>

namespace composia::windowsclassic {

void Theme::apply(controls::Button& button, ButtonStyle style) const {
    using namespace detail;
    button.set_tokens(tokens_);
    const bool compact = style == ButtonStyle::flat || style == ButtonStyle::link;
    const float pad = compact ? 4.f : 10.f;
    auto label = Label::attach(button, tokens_.fontSize, 2 * pad, 23, DWRITE_TEXT_ALIGNMENT_CENTER,
                               compact ? 0.f : 75.f);
    button.set_renderer([label, style, pad, colors = colors_, contrast = contrast_]
        (ScopedSurfaceDraw& draw, const controls::Control& c, State s, const StyleTokens& t) {
        const Paint p{draw, t, s, colors, contrast};
        const auto r = bounds(c);
        const bool down = s.pressed && !s.disabled;
        auto ink = t.foreground;
        if (style == ButtonStyle::link) {
            ink = colors.hotlight;
        } else if (style == ButtonStyle::flat) {
            if (!s.disabled && (s.hovered || down)) {
                if (contrast) {
                    p.fill(r, p.brush(t.accent));
                    ink = t.accentForeground;
                } else {
                    p.edge(r, down ? colors.shadow : colors.highlight3d, down ? colors.highlight3d : colors.shadow);
                }
            }
        } else {
            // The default command has a solid outer frame in addition to the raised face.
            const bool framed = style == ButtonStyle::defaultButton && !s.disabled;
            if (framed) { p.outline(r, t.foreground); }
            p.raised(inset(r, framed ? 1.f : 0.f), down);
            if (contrast && down) { ink = t.accentForeground; }
        }
        const float shift = down && style != ButtonStyle::link ? 1.f : 0.f;
        p.caption(*label, c.name(), {pad + shift, shift, r.width - 2 * pad, r.height},
                  ink, DWRITE_TEXT_ALIGNMENT_CENTER);
        if (style == ButtonStyle::link && !c.name().empty()) {
            const auto width = std::min(r.width - 2 * pad, std::ceil(label->width()));
            p.fill({(r.width - width) / 2, std::floor((r.height + t.fontSize) / 2) + 1, width, 1},
                   p.brush(s.disabled ? t.disabled : ink));
        }
        p.focus(inset(r, style == ButtonStyle::link ? 1.f : 4.f), ink);
    });
}

} // namespace composia::windowsclassic
