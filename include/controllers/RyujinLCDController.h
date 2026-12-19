#pragma once

#include "RGBDevice.h"
#include "SystemStats.h"
#include "ScreenRenderer.h"
#include <memory>
#include <vector>
#include <cstdint>
#include <string>

class RyujinLCDController : public RGBDevice {
public:
    explicit RyujinLCDController(int instanceId = 0);

    std::string GetName() const override;
    std::string GetType() const override { return "Display"; }

    void SetColor(uint8_t r, uint8_t g, uint8_t b) override;
    void SetMode(const std::string& mode) override;

    void UpdateScreen();
    const std::vector<uint8_t>& GetLastFrame() const { return lastFrame_; }

    void SetStatsProvider(std::shared_ptr<SystemStatsProvider> provider);
    int GetInstanceId() const { return instanceId_; }

private:
    int instanceId_;
    std::shared_ptr<SystemStatsProvider> statsProvider_;
    std::vector<uint8_t> lastFrame_;
};
