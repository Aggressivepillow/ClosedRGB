#pragma once

#include <string>
#include <vector>

struct FanCurvePoint {
    float tempC;
    int percent;
};

class FanController {
public:
    virtual ~FanController() = default;
    virtual std::string GetName() const = 0;
    virtual void SetSpeed(int percent) = 0;
    virtual void SetCurve(const std::vector<FanCurvePoint>& curve) = 0;
    virtual int GetCurrentSpeed() const = 0;
};

class CorsairFanStub : public FanController {
public:
    std::string GetName() const override { return "Corsair Commander Fans"; }
    void SetSpeed(int percent) override;
    void SetCurve(const std::vector<FanCurvePoint>& curve) override;
    int GetCurrentSpeed() const override { return currentPercent_; }

private:
    int currentPercent_ = 50;
    std::vector<FanCurvePoint> curve_;
};
