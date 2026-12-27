#include "Drawing.hpp"
#include "Motion.hpp"
#include <composia/Progress.hpp>
#include <algorithm>
#include <cmath>
#include <numbers>

namespace composia::windowsclassic {
namespace {
using namespace detail;

// Retain a two-DIP gap between blocks. The last one clips to the reported value.
void bar(const Paint& p, Rect r, std::optional<float> fraction, float step) {
    const auto& c = p.colors;
    p.fill(r, p.brush(c.background));
    // When a parent constrains the bar below its measured size, keep the blocks.
    const bool framed = r.width > 4 && r.height > 4;
    if (framed) { p.edge(r, c.shadow, c.highlight3d); }
    const auto inner = framed ? inset(r, 2) : r;
    const auto ink = p.brush(p.state.disabled ? p.t.disabled : p.t.accent);
    if (fraction) {
        const float end = inner.width * *fraction;
        if (end <= 0) { return; }
        // Submit one dashed line even when only a small part of a very wide
        // control is visible. Direct2D specifies dash lengths in stroke widths.
        const float width = std::ceil(inner.height * 2 / 3);
        const auto pattern = p.dashes(width / inner.height, 2 / inner.height);
        const float y = inner.y + inner.height / 2;
        p.draw.context()->DrawLine({inner.x, y}, {inner.x + end, y}, ink, inner.height, pattern.get());
    } else {
        // Leave room for the marquee to move even in a short slot. The first
        // step is also the stationary, centered cue for reduced motion.
        const float stride = std::min(inner.width / 5, std::ceil(inner.height * 2 / 3) + 2);
        const float width = stride - std::min(2.f, stride / 3);
        const float count = std::max(5.f, std::floor(inner.width / stride));
        const float mid = std::floor(count / 2);
        const float start = inner.x + (inner.width - width) / 2;
        for (int i = -1; i <= 1; ++i) {
            const float index = std::fmod(step + mid + i, count) - mid;
            const float x = start + index * stride;
            const float left = std::max(inner.x, x);
            p.fill({left, inner.y, std::min(x + width, inner.x + inner.width) - left, inner.height}, ink);
        }
    }
}

void ring(const Paint& p, Rect r, std::optional<float> fraction, float step) {
    const float radius = std::min(r.width, r.height) / 2;
    if (radius <= 0) { return; }
    const float thickness = std::min(4.f, radius / 5);
    const float start = radius * .64f;
    const float end = radius - thickness / 4;
    const auto ink = p.brush(p.state.disabled ? p.t.disabled : p.t.accent);
    const auto track = p.brush(p.colors.shadow);
    const int position = static_cast<int>(std::fmod(step, 12.f));
    for (int i = 0; i < 12; ++i) {
        const bool on = fraction ? i < *fraction * 12 : (i - position + 12) % 12 < 3;
        const float angle = i * std::numbers::pi_v<float> / 6;
        const float x = std::sin(angle), y = -std::cos(angle);
        p.draw.context()->DrawLine({r.width / 2 + x * start, r.height / 2 + y * start},
                                   {r.width / 2 + x * end, r.height / 2 + y * end}, on ? ink : track, thickness);
    }
}
}

void Theme::apply(controls::Progress& progress, ProgressStyle style) const {
    auto tokens = tokens_;
    if (dark_ && !contrast_) { tokens.accent = colors_.hotlight; }
    progress.set_tokens(tokens);
    progress.set_label_measure([style](std::wstring_view) {
        return style == ProgressStyle::ring ? layout::Size{32, 32} : layout::Size{0, 12};
    });
    progress.set_renderer([&progress, style, colors = colors_, contrast = contrast_,
                           motion = Motion{animations_}, busyStart = std::optional<Time>{}]
        (ScopedSurfaceDraw& draw, const controls::Control& control, State s, const StyleTokens& t) mutable {
        const Paint p{draw, t, s, colors, contrast};
        const auto& value = static_cast<const controls::Progress&>(control);
        std::optional<float> fraction;
        float step = 0;
        if (const auto amount = value.value()) {
            fraction = static_cast<float>((*amount - value.minimum()) / (value.maximum() - value.minimum()));
            busyStart.reset();
        } else if (motion.enabled() && !s.disabled) {
            const auto now = Clock::now();
            if (!busyStart) { busyStart = now; }
            const int interval = style == ProgressStyle::ring ? ringInterval : marqueeInterval;
            const auto frame = marquee_frame(std::chrono::duration_cast<std::chrono::milliseconds>(now - *busyStart), interval);
            step = frame.step;
            motion.request([&progress] { progress.invalidate(); }, frame.delay);
        } else {
            busyStart.reset();
        }
        if (style == ProgressStyle::ring) { ring(p, bounds(control), fraction, step); }
        else { bar(p, bounds(control), fraction, step); }
    });
}

} // namespace composia::windowsclassic
