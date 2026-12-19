#pragma once

#include "RGBDevice.h"
#include "SystemStats.h"
#include "ScreenLayout.h"
#include <memory>
#include <vector>
#include <cstdint>
#include <string>
#include <set>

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
    void SetLayout(ScreenLayout layout);
    ScreenLayout GetLayout() const { return currentLayout_; }
    void SetCustomText(const std::string& text);
    void SetSelectedMetrics(const std::set<Metric>& metrics);
    const std::set<Metric>& GetSelectedMetrics() const { return selectedMetrics_; }
    void SetStyle(const ScreenStyle& style);
    ScreenStyle GetStyle() const { return style_; }

private:
    std::shared_ptr<SystemStatsProvider> statsProvider_;
    std::vector<uint8_t> lastFrame_;
    ScreenLayout currentLayout_ = ScreenLayout::Stats;
    std::string customText_;
    std::set<Metric> selectedMetrics_;
    ScreenStyle style_;
};
