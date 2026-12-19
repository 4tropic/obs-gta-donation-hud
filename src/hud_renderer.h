#pragma once

#include <cstdint>
#include <string>

struct HudRenderParams {
    std::wstring amount_text;
    std::wstring balance_text;
    bool show_balance = false;
    float alpha = 1.0f;       // 0..1
    float slide_x = 0.0f;     // logical pixels offset
    float progress = 1.0f;    // 1..0 countdown ring
    float scale = 1.0f;
};

class HudRenderer {
public:
    // Logical OBS source dimensions (compact widget size, fits in Properties preview)
    static constexpr int kLogicalWidth = 460;
    static constexpr int kLogicalHeight = 130;

    // 2x HiDPI internal render resolution for razor-sharp edges
    static constexpr int kSupersample = 2;
    static constexpr int kTexWidth = kLogicalWidth * kSupersample;
    static constexpr int kTexHeight = kLogicalHeight * kSupersample;

    HudRenderer();
    ~HudRenderer();

    HudRenderer(const HudRenderer &) = delete;
    HudRenderer &operator=(const HudRenderer &) = delete;

    // Renders into internal BGRA buffer (kTexWidth * kTexHeight * 4 bytes).
    const uint8_t *Render(const HudRenderParams &params);

    static void PlayCashChime();

private:
    struct Impl;
    Impl *impl_ = nullptr;
};
