#include "hud_renderer.h"

#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <mmsystem.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace {

ULONG_PTR g_gdiplus_token = 0;
LONG g_gdiplus_refs = 0;

void EnsureGdiPlus() {
    if (InterlockedIncrement(&g_gdiplus_refs) == 1) {
        Gdiplus::GdiplusStartupInput input;
        Gdiplus::GdiplusStartup(&g_gdiplus_token, &input, nullptr);
    }
}

void ReleaseGdiPlus() {
    if (InterlockedDecrement(&g_gdiplus_refs) == 0 && g_gdiplus_token != 0) {
        Gdiplus::GdiplusShutdown(g_gdiplus_token);
        g_gdiplus_token = 0;
    }
}

std::vector<uint8_t> BuildCashChimeWav() {
    const int sample_rate = 44100;
    const double dur1 = 0.08;
    const double dur2 = 0.22;
    const int total_samples = static_cast<int>((dur1 + dur2) * sample_rate);
    const int data_bytes = total_samples * 2;

    std::vector<uint8_t> wav(44 + data_bytes, 0);
    auto write_u32 = [&](size_t off, uint32_t v) { std::memcpy(&wav[off], &v, 4); };
    auto write_u16 = [&](size_t off, uint16_t v) { std::memcpy(&wav[off], &v, 2); };

    std::memcpy(&wav[0], "RIFF", 4);
    write_u32(4, 36 + data_bytes);
    std::memcpy(&wav[8], "WAVEfmt ", 8);
    write_u32(16, 16);
    write_u16(20, 1);  // PCM
    write_u16(22, 1);  // mono
    write_u32(24, sample_rate);
    write_u32(28, sample_rate * 2);
    write_u16(32, 2);
    write_u16(34, 16);
    std::memcpy(&wav[36], "data", 4);
    write_u32(40, data_bytes);

    constexpr double kPi = 3.14159265358979323846;
    int split = static_cast<int>(dur1 * sample_rate);
    for (int i = 0; i < total_samples; ++i) {
        double t = static_cast<double>(i) / sample_rate;
        double freq = (i < split) ? 1046.5 : 1318.5;
        double local_t = (i < split) ? t : (t - dur1);
        double local_dur = (i < split) ? dur1 : dur2;
        double env = std::exp(-6.0 * (local_t / local_dur));
        double sample = std::sin(2.0 * kPi * freq * local_t) * env * 0.35;
        int16_t pcm = static_cast<int16_t>(std::clamp(sample, -1.0, 1.0) * 32767.0);
        std::memcpy(&wav[44 + i * 2], &pcm, 2);
    }
    return wav;
}

Gdiplus::FontFamily *CreateHudFontFamily() {
    const wchar_t *candidates[] = {L"Pricedown Bl", L"Pricedown", L"Impact", L"Arial Black"};
    for (const wchar_t *name : candidates) {
        auto *ff = new Gdiplus::FontFamily(name);
        if (ff->IsAvailable()) {
            return ff;
        }
        delete ff;
    }
    return Gdiplus::FontFamily::GenericSansSerif()->Clone();
}

}  // namespace

struct HudRenderer::Impl {
    std::vector<uint8_t> pixels;
    Gdiplus::Bitmap *bitmap = nullptr;
    Gdiplus::Graphics *gfx = nullptr;
    Gdiplus::FontFamily *font_family = nullptr;

    Impl() : pixels(kTexWidth * kTexHeight * 4, 0) {
        EnsureGdiPlus();
        bitmap = new Gdiplus::Bitmap(
            kTexWidth, kTexHeight, kTexWidth * 4, PixelFormat32bppARGB, pixels.data());
        gfx = new Gdiplus::Graphics(bitmap);
        gfx->SetSmoothingMode(Gdiplus::SmoothingModeHighQuality);
        gfx->SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
        gfx->SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
        gfx->SetCompositingQuality(Gdiplus::CompositingQualityHighQuality);
        font_family = CreateHudFontFamily();
    }

    ~Impl() {
        delete font_family;
        delete gfx;
        delete bitmap;
        ReleaseGdiPlus();
    }
};

HudRenderer::HudRenderer() : impl_(new Impl()) {}
HudRenderer::~HudRenderer() { delete impl_; }

const uint8_t *HudRenderer::Render(const HudRenderParams &params) {
    std::memset(impl_->pixels.data(), 0, impl_->pixels.size());
    if (params.alpha <= 0.01f) {
        return impl_->pixels.data();
    }

    Gdiplus::Graphics *g = impl_->gfx;
    g->ResetTransform();

    const BYTE a = static_cast<BYTE>(std::clamp(params.alpha, 0.0f, 1.0f) * 255.0f);
    const float scale = std::clamp(params.scale, 0.5f, 1.35f) * static_cast<float>(kSupersample);

    // Anchor on the right with generous padding so outlines and rings never clip
    g->TranslateTransform(static_cast<float>(kTexWidth) + params.slide_x * kSupersample, 6.0f * kSupersample);
    g->ScaleTransform(scale, scale);

    const float right_pad = 36.0f;
    const float badge_size = 46.0f;
    const float badge_x = -right_pad - badge_size;
    const float badge_y = 6.0f;

    // 100% opaque dark circle background
    Gdiplus::SolidBrush badge_bg(Gdiplus::Color(a, 14, 17, 22));
    g->FillEllipse(&badge_bg, badge_x, badge_y, badge_size, badge_size);

    // Outer ring track (clearly visible full circle)
    Gdiplus::Pen ring_bg(Gdiplus::Color(a, 85, 92, 105), 3.0f);
    g->DrawEllipse(&ring_bg, badge_x - 1.5f, badge_y - 1.5f, badge_size + 3.0f, badge_size + 3.0f);

    // Countdown progress arc
    if (params.progress > 0.01f) {
        Gdiplus::Pen ring_fg(Gdiplus::Color(a, 240, 242, 245), 3.0f);
        ring_fg.SetStartCap(Gdiplus::LineCapRound);
        ring_fg.SetEndCap(Gdiplus::LineCapRound);
        g->DrawArc(&ring_fg, badge_x - 1.5f, badge_y - 1.5f, badge_size + 3.0f, badge_size + 3.0f,
                   -90.0f, 360.0f * std::clamp(params.progress, 0.0f, 1.0f));
    }

    // Green GTA wallet icon inside badge
    const float wx = badge_x + 11.0f;
    const float wy = badge_y + 14.5f;
    Gdiplus::SolidBrush wallet_body(Gdiplus::Color(a, 34, 197, 94));
    Gdiplus::SolidBrush wallet_flap(Gdiplus::Color(a, 21, 128, 61));
    Gdiplus::SolidBrush wallet_btn(Gdiplus::Color(a, 220, 252, 231));
    Gdiplus::Pen wallet_border(Gdiplus::Color(a, 5, 46, 22), 1.4f);

    g->FillRectangle(&wallet_body, wx, wy, 24.0f, 17.0f);
    g->DrawRectangle(&wallet_border, wx, wy, 24.0f, 17.0f);
    g->FillRectangle(&wallet_flap, wx + 13.0f, wy + 5.0f, 11.0f, 7.0f);
    g->DrawRectangle(&wallet_border, wx + 13.0f, wy + 5.0f, 11.0f, 7.0f);
    g->FillEllipse(&wallet_btn, wx + 15.0f, wy + 7.2f, 2.8f, 2.8f);

    // Crisp amount text ("+100 RUB") to the left of the badge
    Gdiplus::StringFormat fmt;
    fmt.SetAlignment(Gdiplus::StringAlignmentFar);
    fmt.SetLineAlignment(Gdiplus::StringAlignmentNear);

    Gdiplus::GraphicsPath amount_path;
    amount_path.AddString(
        params.amount_text.c_str(),
        -1,
        impl_->font_family,
        Gdiplus::FontStyleBold,
        42.0f,
        Gdiplus::PointF(badge_x - 12.0f, badge_y + 1.0f),
        &fmt);

    Gdiplus::Pen outline_pen(Gdiplus::Color(a, 0, 0, 0), 6.0f);
    outline_pen.SetLineJoin(Gdiplus::LineJoinRound);
    Gdiplus::SolidBrush white_brush(Gdiplus::Color(a, 255, 255, 255));
    g->DrawPath(&outline_pen, &amount_path);
    g->FillPath(&white_brush, &amount_path);

    // Optional stream balance below (strictly controlled by show_balance)
    if (params.show_balance && !params.balance_text.empty()) {
        Gdiplus::GraphicsPath bal_path;
        bal_path.AddString(
            params.balance_text.c_str(),
            -1,
            impl_->font_family,
            Gdiplus::FontStyleBold,
            26.0f,
            Gdiplus::PointF(-right_pad, badge_y + badge_size + 10.0f),
            &fmt);

        Gdiplus::Pen bal_outline(Gdiplus::Color(a, 0, 0, 0), 4.5f);
        bal_outline.SetLineJoin(Gdiplus::LineJoinRound);
        Gdiplus::SolidBrush green_brush(Gdiplus::Color(a, 74, 222, 128));
        g->DrawPath(&bal_outline, &bal_path);
        g->FillPath(&green_brush, &bal_path);
    }

    return impl_->pixels.data();
}

void HudRenderer::PlayCashChime() {
    static std::vector<uint8_t> wav = BuildCashChimeWav();
    PlaySoundW(reinterpret_cast<LPCWSTR>(wav.data()), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}
