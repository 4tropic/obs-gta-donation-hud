#include "hud_renderer.h"
#include "net_clients.h"
#include "obs_api.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <deque>
#include <memory>
#include <mutex>
#include <string>

namespace {

obs_module_t *g_obs_module = nullptr;

std::wstring Utf8ToWide(const std::string &s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), &w[0], n);
    return w;
}

std::wstring FormatNumber(double value) {
    wchar_t buf[64];
    double rounded = std::round(value);
    if (std::fabs(value - rounded) < 0.005) {
        long long iv = static_cast<long long>(rounded);
        std::wstring raw = std::to_wstring(iv);
        std::wstring out;
        int count = 0;
        for (int i = static_cast<int>(raw.size()) - 1; i >= 0; --i) {
            if (count > 0 && count % 3 == 0 && raw[i] != L'-') out.push_back(L' ');
            out.push_back(raw[i]);
            ++count;
        }
        std::reverse(out.begin(), out.end());
        return out;
    }
    swprintf_s(buf, L"%.2f", value);
    return buf;
}

struct GtaSource {
    obs_source_t *source = nullptr;
    gs_texture_t *texture = nullptr;
    std::unique_ptr<HudRenderer> renderer;
    std::unique_ptr<DonationManager> net;

    // Settings
    std::atomic<double> duration_sec{5.5};
    std::atomic<float> scale{1.0f};
    std::atomic<bool> sound{true};
    std::atomic<bool> show_balance{false};

    // Animation & queue
    std::mutex queue_mutex;
    std::deque<DonationEvent> queue;
    bool active = false;
    float elapsed = 0.0f;
    double total_balance = 0.0;
    std::wstring current_amount_text;
    std::wstring current_balance_text = L"0 RUB";
    HudRenderParams render_params;
    bool needs_upload = false;
};

const char *gta_get_name(void *) {
    return "GTA Donation HUD";
}

void gta_update(void *data, obs_data_t *settings) {
    auto *ctx = static_cast<GtaSource *>(data);
    double dur = std::clamp(obs_data_get_double(settings, "duration_sec"), 1.5, 15.0);
    float sc = static_cast<float>(std::clamp(obs_data_get_double(settings, "scale"), 0.5, 1.35));
    bool snd = obs_data_get_bool(settings, "sound");
    bool bal = obs_data_get_bool(settings, "show_balance");

    ctx->duration_sec.store(dur);
    ctx->scale.store(sc);
    ctx->sound.store(snd);
    ctx->show_balance.store(bal);

    const char *da = obs_data_get_string(settings, "da_token");
    const char *dx = obs_data_get_string(settings, "dx_token");
    blog(LOG_INFO, "[gta-donation-hud] update: dur=%.1f scale=%.2f sound=%d show_balance=%d da=%d dx=%d",
         dur, sc, snd ? 1 : 0, bal ? 1 : 0, (da && da[0]) ? 1 : 0, (dx && dx[0]) ? 1 : 0);
    ctx->net->Configure(da ? da : "", dx ? dx : "");
}

void *gta_create(obs_data_t *settings, obs_source_t *source) {
    auto *ctx = new GtaSource();
    ctx->source = source;
    ctx->renderer = std::make_unique<HudRenderer>();
    ctx->net = std::make_unique<DonationManager>([ctx](const DonationEvent &ev) {
        std::lock_guard<std::mutex> lock(ctx->queue_mutex);
        ctx->queue.push_back(ev);
    });

    gta_update(ctx, settings);
    return ctx;
}

void gta_destroy(void *data) {
    auto *ctx = static_cast<GtaSource *>(data);
    if (ctx->net) ctx->net->Stop();
    if (ctx->texture) {
        gs_texture_destroy(ctx->texture);
        ctx->texture = nullptr;
    }
    delete ctx;
}

uint32_t gta_get_width(void *) {
    return HudRenderer::kLogicalWidth;
}

uint32_t gta_get_height(void *) {
    return HudRenderer::kLogicalHeight;
}

void gta_get_defaults(obs_data_t *settings) {
    obs_data_set_default_string(settings, "da_token", "");
    obs_data_set_default_string(settings, "dx_token", "");
    obs_data_set_default_double(settings, "duration_sec", 5.5);
    obs_data_set_default_double(settings, "scale", 1.0);
    obs_data_set_default_bool(settings, "sound", true);
    obs_data_set_default_bool(settings, "show_balance", false);
}

bool on_test_donation_clicked(obs_properties_t *, obs_property_t *, void *data) {
    auto *ctx = static_cast<GtaSource *>(data);
    DonationEvent ev;
    ev.amount = 100.0;
    ev.currency = "RUB";
    ev.username = "Neonden";
    ev.source = "test";
    std::lock_guard<std::mutex> lock(ctx->queue_mutex);
    ctx->queue.push_back(ev);
    return false;
}

bool on_reset_balance_clicked(obs_properties_t *, obs_property_t *, void *data) {
    auto *ctx = static_cast<GtaSource *>(data);
    std::lock_guard<std::mutex> lock(ctx->queue_mutex);
    ctx->total_balance = 0.0;
    ctx->current_balance_text = L"0 RUB";
    return false;
}

obs_properties_t *gta_get_properties(void *) {
    obs_properties_t *props = obs_properties_create();
    obs_properties_add_text(props, "da_token", "DonationAlerts (токен или URL виджета)", OBS_TEXT_PASSWORD);
    obs_properties_add_text(props, "dx_token", "DonateX (Настройки -> API -> токен)", OBS_TEXT_PASSWORD);
    obs_properties_add_float_slider(props, "duration_sec", "Длительность показа (сек)", 1.5, 15.0, 0.5);
    obs_properties_add_float_slider(props, "scale", "Масштаб HUD", 0.5, 1.35, 0.05);
    obs_properties_add_bool(props, "sound", "Звук получения денег");
    obs_properties_add_bool(props, "show_balance", "Показывать баланс за стрим");
    obs_properties_add_button(props, "btn_test", "Тестовый донат (+100 RUB)", on_test_donation_clicked);
    obs_properties_add_button(props, "btn_reset", "Сбросить баланс за стрим", on_reset_balance_clicked);
    return props;
}

void gta_video_tick(void *data, float seconds) {
    auto *ctx = static_cast<GtaSource *>(data);

    if (!ctx->active) {
        DonationEvent next;
        bool has_next = false;
        {
            std::lock_guard<std::mutex> lock(ctx->queue_mutex);
            if (!ctx->queue.empty()) {
                next = ctx->queue.front();
                ctx->queue.pop_front();
                has_next = true;
            }
        }
        if (has_next) {
            ctx->active = true;
            ctx->elapsed = 0.0f;
            std::wstring cur = Utf8ToWide(next.currency.empty() ? "RUB" : next.currency);
            ctx->current_amount_text = L"+" + FormatNumber(next.amount) + L" " + cur;
            ctx->total_balance += next.amount;
            ctx->current_balance_text = FormatNumber(ctx->total_balance) + L" " + cur;
            bool bal_on = ctx->show_balance.load();
            blog(LOG_INFO, "[gta-donation-hud] trigger: amount=%.2f total=%.2f show_balance=%d",
                 next.amount, ctx->total_balance, bal_on ? 1 : 0);
            if (ctx->sound.load()) {
                HudRenderer::PlayCashChime();
            }
        }
    }

    if (!ctx->active) {
        return;
    }

    ctx->elapsed += seconds;
    const float total_dur = static_cast<float>(ctx->duration_sec.load());
    if (ctx->elapsed >= total_dur) {
        ctx->active = false;
        return;
    }

    const float slide_dur = 0.14f;
    const float fade_out = 0.18f;
    float alpha = 1.0f;
    float slide_x = 0.0f;

    if (ctx->elapsed < slide_dur) {
        float t = ctx->elapsed / slide_dur;
        float ease = 1.0f - (1.0f - t) * (1.0f - t);
        slide_x = (1.0f - ease) * 32.0f;
    } else if (ctx->elapsed > total_dur - fade_out) {
        alpha = std::clamp((total_dur - ctx->elapsed) / fade_out, 0.0f, 1.0f);
    }

    bool bal_on = ctx->show_balance.load();
    ctx->render_params.amount_text = ctx->current_amount_text;
    ctx->render_params.balance_text = bal_on ? ctx->current_balance_text : L"";
    ctx->render_params.show_balance = bal_on;
    ctx->render_params.alpha = alpha;
    ctx->render_params.slide_x = slide_x;
    ctx->render_params.progress = std::clamp(1.0f - (ctx->elapsed / total_dur), 0.0f, 1.0f);
    ctx->render_params.scale = ctx->scale.load();
    ctx->needs_upload = true;
}

void gta_video_render(void *data, gs_effect_t *) {
    auto *ctx = static_cast<GtaSource *>(data);
    if (!ctx->active) return;

    if (ctx->needs_upload) {
        const uint8_t *pixels = ctx->renderer->Render(ctx->render_params);
        if (!ctx->texture) {
            ctx->texture = gs_texture_create(
                HudRenderer::kTexWidth, HudRenderer::kTexHeight, GS_BGRA, 1, &pixels, GS_DYNAMIC);
        } else {
            gs_texture_set_image(ctx->texture, pixels, HudRenderer::kTexWidth * 4, false);
        }
        ctx->needs_upload = false;
    }

    if (!ctx->texture) return;

    obs_source_draw(ctx->texture, 0, 0, HudRenderer::kLogicalWidth, HudRenderer::kLogicalHeight, false);
}

struct obs_source_info g_gta_source_info = {};

}  // namespace

extern "C" {

OBS_EXPORT uint32_t obs_module_ver(void) {
    return obs_get_version();
}

OBS_EXPORT void obs_module_set_pointer(obs_module_t *module) {
    g_obs_module = module;
}

OBS_EXPORT bool obs_module_load(void) {
    g_gta_source_info.id = "gta_donation_hud_source";
    g_gta_source_info.type = OBS_SOURCE_TYPE_INPUT;
    g_gta_source_info.output_flags = OBS_SOURCE_VIDEO;
    g_gta_source_info.get_name = gta_get_name;
    g_gta_source_info.create = gta_create;
    g_gta_source_info.destroy = gta_destroy;
    g_gta_source_info.get_width = gta_get_width;
    g_gta_source_info.get_height = gta_get_height;
    g_gta_source_info.get_defaults = gta_get_defaults;
    g_gta_source_info.get_properties = gta_get_properties;
    g_gta_source_info.update = gta_update;
    g_gta_source_info.video_tick = gta_video_tick;
    g_gta_source_info.video_render = gta_video_render;
    g_gta_source_info.icon_type = OBS_ICON_TYPE_CUSTOM;

    obs_register_source_s(&g_gta_source_info, sizeof(g_gta_source_info));
    blog(LOG_INFO, "[gta-donation-hud] Plugin loaded successfully");
    return true;
}

OBS_EXPORT void obs_module_unload(void) {
    blog(LOG_INFO, "[gta-donation-hud] Plugin unloaded");
}

OBS_EXPORT const char *obs_module_name(void) {
    return "GTA Donation HUD";
}

OBS_EXPORT const char *obs_module_description(void) {
    return "GTA-style donation notification HUD for DonationAlerts and DonateX";
}

}  // extern "C"
