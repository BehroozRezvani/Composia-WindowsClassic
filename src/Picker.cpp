#include "Drawing.hpp"
#include "Rows.hpp"
#include "Motion.hpp"
#include <composia/Picker.hpp>
#include <dwmapi.h>
#include <algorithm>
#include <climits>
#include <cmath>
#include <utility>

namespace composia::windowsclassic {
namespace {
using namespace detail;

StyleTokens popup_tokens(const Theme& theme, bool menu) {
    auto t = theme.tokens();
    if (!menu) {
        t.background = theme.colors().window;
        t.foreground = theme.colors().windowText;
    }
    t.border = theme.high_contrast() ? t.foreground : theme.colors().shadow;
    t.padding = 2;
    return t;
}

void reset_canvas(const composition::SpriteVisual& canvas) {
    canvas.StopAnimation(L"Opacity");
    canvas.StopAnimation(L"Offset");
    canvas.Opacity(1);
    canvas.Offset({0, 0, 0});
    canvas.Clip(nullptr);
}

// prepareWindow runs before Composia places the popup. Its first paint has
// the final size and direction, even after flipping at the monitor edge.
// A PopupHost paints in the owner's surface and never arms an opening.
struct Opening {
    PopupEffect effect{};
    HWND handle{};
    LONG anchorCenter{};
    composition::SpriteVisual canvas{nullptr};
    Connection closed;

    ~Opening() {
        // Replacing the picker look can drop its old renderer before on_closed.
        try { reset(); } catch (...) { LOG_CAUGHT_EXCEPTION(); }
    }

    void start() {
        const auto kind = std::exchange(effect, PopupEffect::none);
        if (kind == PopupEffect::none) { return; }
        const auto compositor = canvas.Compositor();
        const auto linear = compositor.CreateLinearEasingFunction();
        if (kind == PopupEffect::fade) {
            const auto fade = compositor.CreateScalarKeyFrameAnimation();
            fade.InsertKeyFrame(0, 0);
            fade.InsertKeyFrame(1, 1, linear);
            fade.Duration(popupDuration);
            canvas.StartAnimation(L"Opacity", fade);
        } else {
            RECT frame{};
            if (!GetWindowRect(handle, &frame)) { return; }
            const float from = slide_origin(canvas.Size().y, frame.top, anchorCenter);
            const auto slide = compositor.CreateVector3KeyFrameAnimation();
            slide.InsertKeyFrame(0, {0, from, 0});
            slide.InsertKeyFrame(1, {0, 0, 0}, linear);
            slide.Duration(popupDuration);
            canvas.StartAnimation(L"Offset", slide);
        }
    }

    void reset() {
        effect = PopupEffect::none;
        if (canvas) { reset_canvas(canvas); }
        canvas = nullptr;
        closed.disconnect();
    }
};

LONG anchor_center(const PopupWindow& window, layout::Rect anchor) {
    // The trigger keeps keyboard focus. Its ElementWindow may be a child
    // of the top-level owner reported by PopupWindow.
    HWND owner = GetFocus();
    if (!owner || GetAncestor(owner, GA_ROOT) != window.owner_hwnd()) { owner = window.owner_hwnd(); }
    POINT point{0, std::lround((anchor.y + anchor.height / 2) * GetDpiForWindow(owner) / 96)};
    return ClientToScreen(owner, &point) ? point.y : LONG_MIN;
}

void arrow(const Paint& p, float x, float y, Brush ink) {
    for (int i = 0; i < 4; ++i) { p.fill({x - 3 + i, y - 2 + i, 7.f - 2 * i, 1}, ink); }
}
}

void Theme::apply(controls::Picker& picker) const {
    const bool menu = picker.popup().role() == controls::ListRole::menu;
    picker.set_tokens(tokens_);
    auto label = menu ? Label::attach(picker, tokens_.fontSize, 27, 23, DWRITE_TEXT_ALIGNMENT_LEADING, 75)
                      : std::make_shared<Label>();
    if (!menu) {
        // The name is visible only while the selection is empty. Keep the
        // subscription for exactly as long as this measurement is installed.
        auto changed = std::make_shared<Connection>(picker.on_selection([&picker](auto) {
            picker.invalidate_measure();
        }));
        picker.set_label_measure([&picker, changed, label, font = tokens_.fontSize](std::wstring_view text) {
            const float placeholder = picker.selected() ? 0.f : label->measure(text, font).width + 27;
            return layout::Size{std::max(96 * font / 11, placeholder),
                                std::max(21.f, std::ceil(font * 15 / 11) + 6)};
        });
    }
    picker.set_renderer([label, menu, colors = colors_, contrast = contrast_]
        (ScopedSurfaceDraw& draw, const controls::Control& c, State s, const StyleTokens& t) {
        const auto& trigger = static_cast<const controls::Picker&>(c);
        const auto r = bounds(c);
        const Paint p{draw, t, s, colors, contrast};
        const bool down = !s.disabled && (s.pressed || trigger.expanded());
        const float shift = down ? 1.f : 0.f;
        const float width = std::clamp(r.width - 4, 0.f, 17.f);
        const auto ink = contrast && down ? t.accentForeground : t.foreground;
        if (menu) {
            p.raised(r, down);
            p.caption(*label, c.name(), {7 + shift, shift, r.width - 25, r.height}, ink);
            p.focus(inset(r, 4), ink);
        } else {
            p.sunken(r, s.disabled);
            p.raised({r.width - 2 - width, 2, width, r.height - 4}, down);
            const Rect field{3, 3, r.width - width - 6, r.height - 6};
            const bool active = s.focused && !trigger.expanded() && !s.disabled;
            if (active) { p.fill(field, p.brush(t.accent)); }
            const auto text = trigger.selected() ? trigger.selected_text() : c.name();
            const auto foreground = s.disabled ? t.disabled : active ? t.accentForeground : colors.windowText;
            label->paint(draw, text, t.fontSize, {5, 0, field.width - 4, r.height}, p.brush(foreground));
            p.focus(field, foreground);
        }
        if (width >= 7) {
            const float x = std::floor(r.width - 2 - width / 2) + shift;
            const float y = std::floor(r.height / 2) + shift;
            if (s.disabled && !contrast) {
                arrow(p, x + 1, y + 1, p.disabled_shadow());
            }
            arrow(p, x, y, p.brush(s.disabled ? t.disabled : ink));
        }
    });

    const auto t = popup_tokens(*this, menu);
    picker.set_popup_tokens(t);
    const auto opening = std::make_shared<Opening>();
    picker.set_popup_renderer([opening](ScopedSurfaceDraw& draw, const controls::Control& c, State, const StyleTokens& t) {
        opening->start();
        const auto r = bounds(c);
        draw.context()->FillRectangle({0, 0, r.width, r.height}, draw.solid_brush(t.background));
    });
    set_rows(picker, rows(picker.popup(), *this, true));
    picker.set_popup_presentation({
        .minimumRowHeight = (menu ? 18 : 16) * t.fontSize / 11,
        .padding = menu ? 2.f : 1.f,
        .paintHost = [t, menu, colors = colors_, contrast = contrast_](ScopedSurfaceDraw& draw, layout::Size size) {
            const Paint p{draw, t, {}, colors, contrast};
            const Rect r{0, 0, size.width, size.height};
            if (menu) {
                p.raised(r);
            } else {
                p.fill(r, p.brush(t.background));
                p.outline(r, t.foreground);
            }
        },
        .prepareWindow = [t, menu, opening, animate = animations_, &picker](PopupWindow& window) {
            const auto anchor = picker.viewport_bounds(true);
            // Let the popup's padding form its edge even without DWM border colors.
            window.set_background(menu ? t.border : t.foreground);
            (void)window.set_backdrop(Window::Backdrop::none);
            const auto corners = DWMWCP_DONOTROUND;
            (void)DwmSetWindowAttribute(window.hwnd(), DWMWA_WINDOW_CORNER_PREFERENCE, &corners, sizeof(corners));
            const COLORREF border = DWMWA_COLOR_NONE;
            (void)DwmSetWindowAttribute(window.hwnd(), DWMWA_BORDER_COLOR, &border, sizeof(border));
            opening->reset();
            auto& target = window.composition_target();
            reset_canvas(target.canvas());
            if (!animate) { return; }
            const auto effect = PopupEffects::current().choose(menu);
            if (effect == PopupEffect::none) { return; }
            // Clear any opaque underlay left by the previous look. The popup
            // surface paints its own background, which travels with the rows.
            target.set_background({0, 0, 0, 0});
            opening->effect = effect;
            opening->canvas = target.canvas();
            opening->handle = window.hwnd();
            opening->anchorCenter = anchor_center(window, anchor);
            opening->closed = window.on_closed([weak = std::weak_ptr{opening}](auto) {
                if (auto state = weak.lock()) { state->reset(); }
            });
        }
    });
}

void Theme::apply(controls::ContextMenu& menu) const {
    const auto palette = popup_tokens(*this, true);
    menu.set_tokens(palette);
    []([[maybe_unused]] auto& target, [[maybe_unused]] float fontSize) {
        if constexpr (requires { target.set_measure({}); }) {
            target.set_measure([fontSize](const controls::List& list) { return measure_menu(list, fontSize); });
        }
    }(menu, palette.fontSize);
    menu.set_vertical_padding(2);
    set_rows(menu, rows(menu.list(), *this, true));
}

void Theme::apply(controls::AutoSuggest& suggestions) const {
    suggestions.set_tokens(popup_tokens(*this, false));
    suggestions.set_vertical_padding(0);
    set_rows(suggestions, rows(suggestions.popup(), *this, true));
}
} // namespace composia::windowsclassic
