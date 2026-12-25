#include "Motion.hpp"
#include <composia/Composition.hpp>
#include <winrt/Windows.System.h>
#include <cmath>
#include <utility>

namespace composia::winui3::detail {

float milliseconds(Time now, Time start) {
    return std::chrono::duration<float, std::milli>(now - start).count();
}

float ease(float progress, float x1, float x2) {
    if (progress <= 0) { return 0; }
    if (progress >= 1) { return 1; }
    float lo = 0, hi = 1;
    for (int i = 0; i < 14; ++i) {
        const float t = (lo + hi) / 2, u = 1 - t;
        const float x = 3 * t * u * (u * x1 + t * x2) + t * t * t;
        if (x < progress) { lo = t; } else { hi = t; }
    }
    const float t = (lo + hi) / 2;
    return t * t * (3 - 2 * t);
}

float Transition::sample(Time now) const {
    if (!duration_) { return target_; }
    const float progress = milliseconds(now, start_) / duration_;
    return std::lerp(from_, target_, curve_ == Curve::decelerate ? ease(progress, 0, 0) : ease(progress));
}

float Transition::to(Frame& frame, float target, int duration, Curve curve) {
    if (!initialized_ || !frame.enabled || duration <= 0) {
        *this = Transition{target};
    } else if (target != target_) {
        from_ = sample(frame.now);
        curve_ = curve;
        target_ = target;
        start_ = frame.now;
        duration_ = from_ == target ? 0 : duration;
    }
    if (duration_ && milliseconds(frame.now, start_) >= duration_) { duration_ = 0; }
    frame.moving |= duration_ != 0;
    return sample(frame.now);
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

} // namespace composia::winui3::detail
