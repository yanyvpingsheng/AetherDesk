#pragma once

#include <openxr/openxr.h>

class Hands {
public:
    struct State {
        bool tracked = false;
        XrPosef aim{};
        float trigger = 0, stickX = 0, stickY = 0, grip = 0;
        bool primary = false, secondary = false, stickClick = false;
    };

    State left, right;

    Hands() = default;
    Hands(const Hands&) = delete;
    Hands& operator=(const Hands&) = delete;

    // Attach once per session. Destroy before destroying that session.
    void setup(XrInstance, XrSession);
    void update(XrSpace base, XrTime predictedTime);
    void clear() noexcept;
    void destroy() noexcept;

private:
    XrSession session_ = XR_NULL_HANDLE;
    XrActionSet set_ = XR_NULL_HANDLE;
    XrPath paths_[2]{};
    XrSpace spaces_[2]{};
    XrAction aim_{}, trigger_{}, stick_{}, grip_{}, primary_{}, secondary_{}, stickClick_{};
    State sample(int hand, XrSpace base, XrTime predictedTime) const;
};
