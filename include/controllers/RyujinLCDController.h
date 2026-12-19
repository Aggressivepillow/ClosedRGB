#pragma once

#include "RGBDevice.h"
#include "SystemStats.h"
#include "ScreenRenderer.h"
#include <memory>
#include <vector>
#include <cstdint>

class RyujinLCDController : public RGBDevice {
public:
    RyujinLCDController();

    std::string GetName() const override { return "ASUS Ryujin II LCD"; }
    std::string GetType() const override { return "Display"; }

    void SetColor(uint8_t r, uint8_t g, uint8_t b) override;
    void SetMode(const std::string& mode) override;

    void UpdateScreen();
    const std::vector<uint8_t>& GetLastFrame() const { return lastFrame_; }

    void SetStatsProvider(std::shared_ptr<SystemStatsProvider> provider);

private:
    std::shared_ptr<SystemStatsProvider> statsProvider_;
    std::vector<uint8_t> lastFrame_;
};
