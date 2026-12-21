#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace einstein::ui {

// 只记录相对按钮原有悬停位置的偏移。快速切换时以当前画面为新起点。
class MenuReentry {
public:
    static constexpr int count=9;
    struct Pose {
        float x = 0;
        float tail = 0;
    };

    void select(int row, double now) {
        if (row == selected_) return;
        for (int i=0; i<count; ++i) start_[i] = pose(i,now);
        selected_ = row;
        started_ = now;
    }

    Pose pose(int row, double now) const {
        const float elapsed = float(now-started_);
        if (selected_<0 || elapsed>=duration) return {};
        const int distance = std::abs(row-selected_);
        const float delay = distance*.007f;
        const float travel = std::max(12.f, distance==0 ? 48.f : 40.f-8*distance);
        const auto sample = [&](float initial, float lag) {
            const float t = (elapsed-delay-lag)/(duration-delay-lag);
            if (t<=0) return initial;
            if (t<.25f) return ease(initial,-travel,t/.25f);
            if (t<.68f) return ease(-travel,travel*.25f,(t-.25f)/.43f);
            return ease(travel*.25f,0,(t-.68f)/.32f);
        };
        const float x = sample(start_[row].x,0);
        // 尾标晚半拍，但不让它压住中文末字或滑出底纸。
        const float tail = sample(start_[row].x+start_[row].tail,.012f);
        return {x,std::clamp(tail-x,-4.f,6.f)};
    }
private:
    static constexpr float duration = .120f;
    static float ease(float a,float b,float t) {
        return a+(b-a)*t*t*(3-2*t);
    }
    int selected_ = -1;
    double started_ = 0;
    std::array<Pose,count> start_{};
};
} // namespace einstein::ui
