#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifdef _WIN32
#define OBS_EXPORT __declspec(dllexport)
#define OBS_IMPORT __declspec(dllimport)
#else
#define OBS_EXPORT __attribute__((visibility("default")))
#define OBS_IMPORT
#endif

/* Opaque OBS types */
typedef struct obs_module obs_module_t;
typedef struct obs_source obs_source_t;
typedef struct obs_data obs_data_t;
typedef struct obs_properties obs_properties_t;
typedef struct obs_property obs_property_t;
typedef struct gs_texture gs_texture_t;
typedef struct gs_effect gs_effect_t;
typedef struct obs_missing_files obs_missing_files_t;

struct obs_mouse_event;
struct obs_key_event;
struct obs_source_frame;
struct obs_audio_data;
struct obs_source_audio_mix;
struct audio_output_data;

/* Enums matching libobs ABI */
enum obs_source_type {
    OBS_SOURCE_TYPE_INPUT = 0,
    OBS_SOURCE_TYPE_FILTER,
    OBS_SOURCE_TYPE_TRANSITION,
    OBS_SOURCE_TYPE_SCENE,
};

enum obs_icon_type {
    OBS_ICON_TYPE_UNKNOWN = 0,
    OBS_ICON_TYPE_IMAGE,
    OBS_ICON_TYPE_COLOR,
    OBS_ICON_TYPE_SLIDESHOW,
    OBS_ICON_TYPE_AUDIO_INPUT,
    OBS_ICON_TYPE_AUDIO_OUTPUT,
    OBS_ICON_TYPE_DESKTOP_CAPTURE,
    OBS_ICON_TYPE_WINDOW_CAPTURE,
    OBS_ICON_TYPE_GAME_CAPTURE,
    OBS_ICON_TYPE_CAMERA,
    OBS_ICON_TYPE_TEXT,
    OBS_ICON_TYPE_MEDIA,
    OBS_ICON_TYPE_BROWSER,
    OBS_ICON_TYPE_CUSTOM,
    OBS_ICON_TYPE_PROCESS_AUDIO_OUTPUT,
};

enum obs_media_state {
    OBS_MEDIA_STATE_NONE = 0,
    OBS_MEDIA_STATE_PLAYING,
    OBS_MEDIA_STATE_OPENING,
    OBS_MEDIA_STATE_BUFFERING,
    OBS_MEDIA_STATE_PAUSED,
    OBS_MEDIA_STATE_STOPPED,
    OBS_MEDIA_STATE_ENDED,
    OBS_MEDIA_STATE_ERROR,
};

enum gs_color_format {
    GS_UNKNOWN = 0,
    GS_A8,
    GS_R8,
    GS_RGBA,
    GS_BGRX,
    GS_BGRA,
};

enum gs_color_space {
    GS_CS_SRGB = 0,
    GS_CS_SRGB_16F,
    GS_CS_709_EXTENDED,
    GS_CS_709_SCRGB,
};

enum obs_text_type {
    OBS_TEXT_DEFAULT = 0,
    OBS_TEXT_PASSWORD,
    OBS_TEXT_MULTILINE,
    OBS_TEXT_INFO,
};

#define OBS_SOURCE_VIDEO (1 << 0)
#define OBS_SOURCE_SRGB (1 << 15)
#define GS_BUILD_MIPMAPS (1 << 0)
#define GS_DYNAMIC (1 << 1)

#define LOG_ERROR 100
#define LOG_WARNING 200
#define LOG_INFO 300
#define LOG_DEBUG 400

typedef void (*obs_source_enum_proc_t)(obs_source_t *parent, obs_source_t *child, void *param);
typedef bool (*obs_property_clicked_t)(obs_properties_t *props, obs_property_t *property, void *data);

struct obs_source_info {
    const char *id;
    enum obs_source_type type;
    uint32_t output_flags;

    const char *(*get_name)(void *type_data);
    void *(*create)(obs_data_t *settings, obs_source_t *source);
    void (*destroy)(void *data);
    uint32_t (*get_width)(void *data);
    uint32_t (*get_height)(void *data);

    void (*get_defaults)(obs_data_t *settings);
    obs_properties_t *(*get_properties)(void *data);
    void (*update)(void *data, obs_data_t *settings);

    void (*activate)(void *data);
    void (*deactivate)(void *data);
    void (*show)(void *data);
    void (*hide)(void *data);
    void (*video_tick)(void *data, float seconds);
    void (*video_render)(void *data, gs_effect_t *effect);

    struct obs_source_frame *(*filter_video)(void *data, struct obs_source_frame *frame);
    struct obs_audio_data *(*filter_audio)(void *data, struct obs_audio_data *audio);
    void (*enum_active_sources)(void *data, obs_source_enum_proc_t enum_callback, void *param);
    void (*save)(void *data, obs_data_t *settings);
    void (*load)(void *data, obs_data_t *settings);

    void (*mouse_click)(void *data, const struct obs_mouse_event *event, int32_t type, bool mouse_up, uint32_t click_count);
    void (*mouse_move)(void *data, const struct obs_mouse_event *event, bool mouse_leave);
    void (*mouse_wheel)(void *data, const struct obs_mouse_event *event, int x_delta, int y_delta);
    void (*focus)(void *data, bool focus);
    void (*key_click)(void *data, const struct obs_key_event *event, bool key_up);
    void (*filter_remove)(void *data, obs_source_t *source);

    void *type_data;
    void (*free_type_data)(void *type_data);

    bool (*audio_render)(void *data, uint64_t *ts_out, struct obs_source_audio_mix *audio_output, uint32_t mixers, size_t channels, size_t sample_rate);
    void (*enum_all_sources)(void *data, obs_source_enum_proc_t enum_callback, void *param);
    void (*transition_start)(void *data);
    void (*transition_stop)(void *data);
    void (*get_defaults2)(void *type_data, obs_data_t *settings);
    obs_properties_t *(*get_properties2)(void *data, void *type_data);
    bool (*audio_mix)(void *data, uint64_t *ts_out, struct audio_output_data *audio_output, size_t channels, size_t sample_rate);

    enum obs_icon_type icon_type;

    void (*media_play_pause)(void *data, bool pause);
    void (*media_restart)(void *data);
    void (*media_stop)(void *data);
    void (*media_next)(void *data);
    void (*media_previous)(void *data);
    int64_t (*media_get_duration)(void *data);
    int64_t (*media_get_time)(void *data);
    void (*media_set_time)(void *data, int64_t miliseconds);
    enum obs_media_state (*media_get_state)(void *data);

    uint32_t version;
    const char *unversioned_id;

    obs_missing_files_t *(*missing_files)(void *data);
    enum gs_color_space (*video_get_color_space)(void *data, size_t count, const enum gs_color_space *preferred_spaces);
    void (*filter_add)(void *data, obs_source_t *source);
};

/* Imported libobs functions */
OBS_IMPORT uint32_t obs_get_version(void);
OBS_IMPORT void obs_register_source_s(const struct obs_source_info *info, size_t size);
OBS_IMPORT void obs_source_draw(gs_texture_t *image, int x, int y, uint32_t cx, uint32_t cy, bool flip);

OBS_IMPORT gs_texture_t *gs_texture_create(uint32_t width, uint32_t height, enum gs_color_format color_format, uint32_t levels, const uint8_t **data, uint32_t flags);
OBS_IMPORT void gs_texture_set_image(gs_texture_t *tex, const uint8_t *data, uint32_t linesize, bool invert);
OBS_IMPORT void gs_texture_destroy(gs_texture_t *tex);

OBS_IMPORT obs_properties_t *obs_properties_create(void);
OBS_IMPORT obs_property_t *obs_properties_add_text(obs_properties_t *props, const char *name, const char *description, enum obs_text_type type);
OBS_IMPORT obs_property_t *obs_properties_add_bool(obs_properties_t *props, const char *name, const char *description);
OBS_IMPORT obs_property_t *obs_properties_add_int(obs_properties_t *props, const char *name, const char *description, int min, int max, int step);
OBS_IMPORT obs_property_t *obs_properties_add_float_slider(obs_properties_t *props, const char *name, const char *description, double min, double max, double step);
OBS_IMPORT obs_property_t *obs_properties_add_button(obs_properties_t *props, const char *name, const char *text, obs_property_clicked_t callback);

OBS_IMPORT void obs_data_set_default_string(obs_data_t *data, const char *name, const char *val);
OBS_IMPORT void obs_data_set_default_bool(obs_data_t *data, const char *name, bool val);
OBS_IMPORT void obs_data_set_default_int(obs_data_t *data, const char *name, long long val);
OBS_IMPORT void obs_data_set_default_double(obs_data_t *data, const char *name, double val);

OBS_IMPORT const char *obs_data_get_string(obs_data_t *data, const char *name);
OBS_IMPORT bool obs_data_get_bool(obs_data_t *data, const char *name);
OBS_IMPORT long long obs_data_get_int(obs_data_t *data, const char *name);
OBS_IMPORT double obs_data_get_double(obs_data_t *data, const char *name);

OBS_IMPORT void blog(int log_level, const char *format, ...);

#ifdef __cplusplus
}
#endif
