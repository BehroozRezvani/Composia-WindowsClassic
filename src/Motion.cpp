#include "Motion.hpp"
#include <composia/Composition.hpp>
#include <winrt/Windows.System.h>
#include <utility>

namespace composia::windowsclassic::detail {

PopupEffects PopupEffects::current() noexcept {
    const auto setting = [](UINT key) {
        BOOL enabled{};
        return SystemParametersInfoW(key, 0, &enabled, 0) && enabled;
    };
    if (!setting(SPI_GETUIEFFECTS)) { return {}; }
    return {true, setting(SPI_GETCOMBOBOXANIMATION), setting(SPI_GETMENUANIMATION), setting(SPI_GETMENUFADE)};
}

// Direct2D controls share one surface and have no individual Composition visual.
// Only one UI-thread wake can be pending per renderer, even during a paint retry.
struct Motion::Pending {
    winrt::Windows::System::DispatcherQueueTimer timer{nullptr};
    std::function<void()> paint;
    Time due{};
    ~Pending() {
        try { if (timer && paint) { timer.Stop(); } } catch (...) { LOG_CAUGHT_EXCEPTION(); }
    }
};

void Motion::request(std::function<void()> repaint, int delay) {
    if (!enabled_) { return; }
    if (!pending_) {
        auto queue = winrt::Windows::System::DispatcherQueue::GetForCurrentThread();
        if (!queue) { return; }
        auto pending = std::make_shared<Pending>();
        pending->timer = queue.CreateTimer();
        pending->timer.IsRepeating(false);
        pending->timer.Tick([weak = std::weak_ptr{pending}](const auto&, const auto&) noexcept {
            auto state = weak.lock();
            if (!state) { return; }
            auto paint = std::exchange(state->paint, {});
            try { if (paint) { paint(); } } catch (...) { LOG_CAUGHT_EXCEPTION(); }
        });
        pending_ = std::move(pending);
    }
    const auto interval = std::chrono::milliseconds{delay};
    const auto due = Clock::now() + interval;
    const bool earlier = !pending_->paint || due < pending_->due;
    pending_->paint = std::move(repaint);
    if (!earlier) { return; }
    pending_->due = due;
    pending_->timer.Interval(interval);
    pending_->timer.Start();
}

} // namespace composia::windowsclassic::detail
