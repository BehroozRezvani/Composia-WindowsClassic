#pragma once

#include <chrono>
#include <functional>
#include <memory>

namespace composia::windowsclassic::detail {

using Clock = std::chrono::steady_clock;
using Time = Clock::time_point;

// PBM_SETMARQUEE's default update interval. The optional 12-spoke ring
// keeps a separate cadence so it turns about once per second.
inline constexpr int marqueeInterval = 30;
inline constexpr int ringInterval = 90;
inline constexpr std::chrono::milliseconds popupDuration{200};

struct MarqueeFrame {
    float step;
    int delay;
};

constexpr MarqueeFrame marquee_frame(std::chrono::milliseconds elapsed, int interval) noexcept {
    // Align the next step to the clock even after a delayed repaint.
    return {static_cast<float>(elapsed.count() / interval), interval - static_cast<int>(elapsed.count() % interval)};
}

enum class PopupEffect { none, slide, fade };

struct PopupEffects {
    bool enabled{}, comboSlide{}, menuAnimation{}, menuFade{};

    static PopupEffects current() noexcept;
    constexpr PopupEffect choose(bool menu) const noexcept {
        if (!enabled) { return PopupEffect::none; }
        if (!menu) { return comboSlide ? PopupEffect::slide : PopupEffect::none; }
        if (!menuAnimation) { return PopupEffect::none; }
        return menuFade ? PopupEffect::fade : PopupEffect::slide;
    }
};

constexpr float slide_origin(float height, long popupTop, long anchorCenter) noexcept {
    return popupTop < anchorCenter ? height : -height;
}

// A busy control requests its next repaint only when actually painted.
class Motion {
public:
    explicit Motion(bool enabled) : enabled_(enabled) {}
    [[nodiscard]] bool enabled() const noexcept { return enabled_; }
    void request(std::function<void()> repaint, int delay);
private:
    struct Pending;
    std::shared_ptr<Pending> pending_;
    bool enabled_;
};

} // namespace composia::windowsclassic::detail
