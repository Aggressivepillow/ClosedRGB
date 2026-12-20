#include "FanControl.h"
#include <algorithm>
#include "Logger.h"

void CorsairFanStub::SetSpeed(int percent) {
    currentPercent_ = std::max(0, std::min(100, percent));
    LOG_INFO("Corsair fan speed set to " << currentPercent_ << "%");
}

void CorsairFanStub::SetCurve(const std::vector<FanCurvePoint>& curve) {
    curve_ = curve;
    LOG_INFO("Corsair fan curve set (" << curve.size() << " points)");
}
