#include "Drawing.hpp"
#include "Rows.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace composia::windowsclassic {
namespace detail {
namespace {
constexpr float menuTrailing = 14;
constexpr float rowMargin = 3, checkWidth = 17, treeWidth = 14;
constexpr float shortcutShare = .45f, shortcutGap = 10;

float level_indent(const controls::Items& items, std::size_t index) {
    return items.level ? 16 * static_cast<float>(items.level(index)) : 0;
}

struct Row { Label label, shortcut; };

void expander(const Paint& p, float x, float y, bool open, Brush ink, std::uint32_t border) {
    p.outline({x, y - 4, 9, 9}, border);
    p.fill({x + 2, y, 5, 1}, ink);
    if (!open) { p.fill({x + 4, y - 2, 1, 5}, ink); }
}
}

layout::Size measure_menu(const controls::List& list, float fontSize) {
    // The menu can be repopulated between openings. Only measure text the theme draws.
    const auto& items = list.items();
    Label label;
    layout::Size result{0, std::ceil(18 * fontSize / 11)};
    for (std::size_t i = 0; i < items.count; ++i) {
        if (items.separator && items.separator(i)) { continue; }
        const auto text = label.measure(items.label(i), fontSize);
        float width = text.width;
        float height = text.height;
        if (items.accelerator) {
            if (const auto key = items.accelerator(i); !key.empty()) {
                const auto shortcut = label.measure(key, fontSize);
                // The shortcut gets at most this fraction of the text area.
                width = std::max(width + shortcutGap + shortcut.width, std::ceil(shortcut.width / shortcutShare));
                height = std::max(height, shortcut.height);
            }
        }
        if (items.level || items.expanded) { width += treeWidth + level_indent(items, i); }
        result.width = std::max(result.width, width);
        result.height = std::max(result.height, height + 2);
    }
    result.width += rowMargin + menuTrailing + checkWidth;
    return result;
}

// Cache only shaped labels for visible rows. The list owns this renderer.
RowPainters rows(const controls::List& list, const Theme& theme, bool popup) {
    auto focus = [&list, colors = theme.colors(), contrast = theme.high_contrast()]
        (ScopedSurfaceDraw& draw, std::size_t, std::wstring_view, layout::Size size, State s, const StyleTokens& t) {
        if (!s.focusVisible || s.disabled) { return; }
        const Paint p{draw, t, s, colors, contrast};
        const Rect r{0, 0, size.width, size.height};
        // Restore the gaps between the dots if row content covered the fill.
        if (list.items().content) { p.outline(r, s.selected ? t.accent : t.background); }
        p.focus(r, s.selected ? t.accentForeground : t.foreground);
    };
    auto row = [&list, popup, colors = theme.colors(), contrast = theme.high_contrast(), cache = std::array<Row, 32>{}]
        (ScopedSurfaceDraw& draw, std::size_t i, std::wstring_view text, layout::Size size, State s, const StyleTokens& t) mutable {
        const Paint p{draw, t, s, colors, contrast};
        auto& row = cache[i % cache.size()];
        const bool menu = list.role() == controls::ListRole::menu;
        // Selection is the row Enter activates. Composia doesn't move it on hover.
        const bool over = !s.disabled && (menu || popup) && (s.pressed || s.hovered);
        const bool hot = !s.disabled && (s.selected || (over && !list.current()));
        const Rect r{0, 0, size.width, size.height};
        if (hot) { p.fill(r, p.brush(t.accent)); }
        else if (over) { p.outline(r, t.border); }
        const auto ink = s.disabled ? t.disabled : hot ? t.accentForeground : t.foreground;
        const auto& items = list.items();
        const float y = std::floor(size.height / 2);
        float left = rowMargin;
        if (items.level || items.expanded) {
            left += level_indent(items, i);
            if (items.expanded) {
                if (auto open = items.expanded(i)) { expander(p, left, y, *open, p.brush(ink), ink); }
            }
            left += treeWidth;
        }
        if (menu || items.checked) {
            if (s.checked) { p.check(left + 3, y - 3, p.brush(ink)); }
            left += checkWidth;
        }
        float right = size.width - (menu ? menuTrailing : rowMargin);
        if (items.accelerator) {
            const auto key = items.accelerator(i);
            if (!key.empty()) {
                const float width = std::max(0.f, (right - left) * shortcutShare);
                p.caption(row.shortcut, key, {right - width, 0, width, size.height}, ink, DWRITE_TEXT_ALIGNMENT_TRAILING);
                right -= std::min(width, std::ceil(row.shortcut.width())) + shortcutGap;
            }
        }
        p.caption(row.label, text, {left, 0, right - left, size.height}, ink);
    };
    return {std::move(row), std::move(focus)};
}
}

namespace {
// Older 0.4 SDKs can only paint above children through the scrollbar.
template<class View>
concept HasOverlay = requires(View& view) { view.set_overlay_renderer({}); };

constexpr bool hasOverlay = HasOverlay<controls::ScrollView>;

template<class View>
void set_focus_renderer(View& view, controls::Control::Renderer paint) {
    if constexpr (HasOverlay<View>) { view.set_overlay_renderer(std::move(paint)); }
    else { view.set_renderer(std::move(paint)); }
}
}

void Theme::apply(controls::ScrollView& view) const {
    view.set_tokens(tokens_);
    if constexpr (hasOverlay) { view.set_renderer({}); }
    set_focus_renderer(view, [colors = colors_, contrast = contrast_]
        (ScopedSurfaceDraw& draw, const controls::Control& c, controls::State s, const controls::StyleTokens& t) {
        const auto& view = static_cast<const controls::ScrollView&>(c);
        if (hasOverlay || !view.scrollbar() || view.scroll_limit() == 0) {
            detail::Paint{draw, t, s, colors, contrast}.focus(detail::bounds(c), t.foreground);
        }
    });
    view.set_scrollbar_renderer([colors = colors_, contrast = contrast_]
        (ScopedSurfaceDraw& draw, const controls::ScrollView& view, const controls::ScrollView::Scrollbar& bar,
         const controls::StyleTokens& t) {
        const detail::Paint p{draw, t, view.state(), colors, contrast};
        // Draw a persistent bar across the 12-DIP pointer gutter. Keep the
        // framework's exact drag and page boundaries along the scroll axis.
        const auto r = detail::bounds(view);
        const bool vertical = bar.track.height > bar.track.width;
        const auto breadth = std::min(12.f, vertical ? r.width : r.height);
        const auto track = vertical ? layout::Rect{r.width - breadth, 0, breadth, r.height}
                                    : layout::Rect{0, r.height - breadth, r.width, breadth};
        const auto thumb = vertical ? layout::Rect{track.x, bar.thumb.y, breadth, bar.thumb.height}
                                    : layout::Rect{bar.thumb.x, track.y, bar.thumb.width, breadth};
        p.fill(track, p.brush(contrast ? colors.window : colors.light3d));
        p.raised(thumb, bar.dragging);
        if (!hasOverlay && p.state.focusVisible && !dynamic_cast<const controls::List*>(&view)) {
            p.focus(r, t.foreground);
        }
    });
}

void Theme::apply(controls::List& list) const {
    apply(static_cast<controls::ScrollView&>(list));
    auto t = tokens_;
    if (list.role() != controls::ListRole::menu) {
        t.background = colors_.window;
        t.foreground = colors_.windowText;
    }
    list.set_tokens(t);
    list.set_reserve_scrollbar_gutter(true);
    if constexpr (hasOverlay) {
        list.set_renderer([](ScopedSurfaceDraw& draw, const controls::Control& c, controls::State,
                             const controls::StyleTokens& t) {
            const auto b = c.bounds();
            draw.context()->FillRectangle({0, 0, b.width, b.height}, draw.solid_brush(t.background));
        });
    }
    set_focus_renderer(list, [&list, colors = colors_, contrast = contrast_, outlined = false]
        (ScopedSurfaceDraw& draw, const controls::Control& c, controls::State s, const controls::StyleTokens& tokens) mutable {
            const auto r = detail::bounds(c);
            const detail::Paint p{draw, tokens, s, colors, contrast};
            if constexpr (!hasOverlay) { p.fill(r, p.brush(tokens.background)); }
            const bool show = s.focusVisible && !list.current();
            // Moving to a heading can invalidate only one row. Clear the old full-list cue too.
            if (outlined && !show) { list.invalidate(); }
            outlined = show;
            if (show) { p.focus(r, tokens.foreground); }
        });
    detail::set_rows(list, detail::rows(list, *this, false));
    list.set_separator_renderer([colors = colors_, contrast = contrast_]
        (ScopedSurfaceDraw& draw, std::size_t, layout::Size size, const controls::StyleTokens& t) {
        const detail::Paint p{draw, t, {}, colors, contrast};
        const float y = std::floor(size.height / 2);
        p.fill({2, y - 1, size.width - 4, 1}, p.brush(contrast ? t.foreground : colors.shadow));
        if (!contrast) { p.fill({2, y, size.width - 4, 1}, p.brush(colors.highlight3d)); }
    });
}

} // namespace composia::windowsclassic
