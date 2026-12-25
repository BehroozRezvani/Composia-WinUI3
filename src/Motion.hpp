#pragma once

#include <chrono>
#include <functional>
#include <memory>

namespace composia::winui3::detail {

using Clock = std::chrono::steady_clock;
using Time = Clock::time_point;
inline constexpr int faster = 83, fast = 167, normal = 250;

struct Frame {
    Time now;
    bool enabled;
    bool moving{};
};

// Milliseconds. The timing curve has control points (x1, 0) and (x2, 1).
float ease(float progress, float x1 = .2f, float x2 = 0);
float milliseconds(Time now, Time start);

// The first paint shows the current value. Retargeting starts at the current
// point on the old curve, including when input reverses before the next paint.
class Transition {
public:
    enum class Curve { standard, decelerate };
    Transition() = default;
    explicit Transition(float initial) : target_(initial), initialized_(true) {}
    float to(Frame&, float target, int duration = fast, Curve = Curve::standard);
private:
    float sample(Time) const;
    Time start_{};
    float from_{}, target_{};
    int duration_{};
    bool initialized_{};
    Curve curve_{};
};

// Each renderer owns its pending repaint. A frame must be requested again from
// the next paint, so a clipped or detached control cannot run a background loop.
class Motion {
public:
    explicit Motion(bool enabled) : enabled_(enabled) {}
    [[nodiscard]] Frame frame() const { return {Clock::now(), enabled_}; }
    void request(std::function<void()> repaint, int delay = 16);
private:
    struct Pending;
    std::shared_ptr<Pending> pending_;
    bool enabled_;
};

} // namespace composia::winui3::detail
