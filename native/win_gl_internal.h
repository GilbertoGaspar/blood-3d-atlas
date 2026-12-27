#ifndef WIN_GL_INTERNAL_H
#define WIN_GL_INTERNAL_H

#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <GL/gl.h>
#include <stdint.h>
#include <stddef.h>

typedef struct WinGlInput {
    float dt_sec;
    float raw_dt_sec;
    float drag_dx;
    float drag_dy;
    float pan_dx;
    float pan_dy;
    float wheel;
    uint32_t key_mask;
    int32_t floor_cmd;
    int32_t toggle_markers;
    int32_t toggle_hud;
    int32_t reset_cam;
    int32_t ui_action;
    int32_t width;
    int32_t height;
} WinGlInput;

typedef struct WinGlUiState {
    int32_t width;
    int32_t height;
    int32_t floor_filter;
    int32_t markers_on;
    int32_t show_ui;
    int32_t show_options;
    int32_t show_grid;
    int32_t wireframe;
    int32_t auto_rotate;
    int32_t show_controls;
    int32_t vsync_on;
    int32_t triangle_count;
    int32_t marker_count;
    int32_t fps;
    float toast_alpha;
} WinGlUiState;

enum {
    UI_ACTION_NONE             = 0,
    UI_ACTION_OPEN_FILE        = 1,
    UI_ACTION_OPEN_FOLDER      = 2,
    UI_ACTION_LOAD_DEFAULT     = 3,
    UI_ACTION_RESET_CAM        = 4,
    UI_ACTION_TOGGLE_OPTIONS   = 5,
    UI_ACTION_FLOOR_ALL        = 6,
    UI_ACTION_FLOOR_1          = 7,
    UI_ACTION_FLOOR_2          = 8,
    UI_ACTION_TOGGLE_MARKERS   = 9,
    UI_ACTION_TOGGLE_GRID      = 10,
    UI_ACTION_TOGGLE_WIREFRAME = 11,
    UI_ACTION_TOGGLE_AUTOROT   = 12,
    UI_ACTION_TOGGLE_CONTROLS  = 13,
    UI_ACTION_CAM_ISO          = 14,
    UI_ACTION_CAM_TOP          = 15,
    UI_ACTION_CAM_FRONT        = 16,
    UI_ACTION_SHOW_UI          = 17,
    UI_ACTION_TOGGLE_VSYNC     = 18
};

typedef struct UiRect {
    float x;
    float y;
    float w;
    float h;
    int32_t action;
} UiRect;

#define MAX_UI_RECTS 32

typedef struct GlGlyph {
    float u0;
    float v0;
    float u1;
    float v1;
    float w;
    float h;
    float xoff;
    float yoff;
    float advance;
} GlGlyph;

typedef struct GlFontAtlas {
    GLuint tex;
    float line_height;
    GlGlyph glyphs[96]; // ASCII 32..127
} GlFontAtlas;

typedef BOOL (WINAPI *PFNWGLSWAPINTERVALEXTPROC)(int);

typedef struct WinGlState {
    HWND hwnd;
    HDC hdc;
    HGLRC hglrc;
    PFNWGLSWAPINTERVALEXTPROC swap_interval_fn;
    int32_t running;
    int32_t width;
    int32_t height;
    int com_init;
    int class_registered;

    int left_down;
    int right_down;
    int last_mx;
    int last_my;
    int mouse_x;
    int mouse_y;

    float drag_dx;
    float drag_dy;
    float pan_dx;
    float pan_dy;
    float wheel;
    int32_t floor_cmd;
    int32_t toggle_markers;
    int32_t toggle_hud;
    int32_t reset_cam;
    int32_t ui_action;

    int32_t show_grid;
    int32_t wireframe;

    int32_t ui_visible;
    int32_t options_visible;
    UiRect ui_rects[MAX_UI_RECTS];
    int32_t ui_rect_count;
    float panel_x;
    float panel_y;
    float panel_w;
    float panel_h;

    char dropped_path[1024];
    int32_t has_dropped_path;

    GlFontAtlas font_title;
    GlFontAtlas font_ui;
    GlFontAtlas font_mono;

    LARGE_INTEGER qpc_freq;
    LARGE_INTEGER qpc_prev;
    int qpc_ready;
} WinGlState;

extern WinGlState g_win;

// Internal cross-module functions: gl_scene.c
void win_gl_setup_gl_state(void);

// Internal cross-module functions: gl_font.c
void win_gl_init_fonts(void);
void win_gl_free_fonts(void);
float font_measure_text(const GlFontAtlas* font, const char* text);
void font_truncate_ellipsis(
    const GlFontAtlas* font,
    const char* src,
    float max_w,
    char* out,
    size_t out_cap
);
void ui_draw_text(const GlFontAtlas* font, float x, float y, const char* text);

// Internal cross-module functions: ui_panel.c
int win_gl_pt_in_rect(float mx, float my, float x, float y, float w, float h);
int win_gl_point_in_ui(float mx, float my);
int32_t win_gl_hit_test_ui(float mx, float my);

// Public FFI exports
int32_t win_gl_open(int32_t width, int32_t height, const char* title);
void win_gl_close(void);
int32_t win_gl_poll(WinGlInput* out);
void win_gl_set_vsync(int32_t enabled);
void win_gl_reset_frame_timer(void);
void win_gl_set_render_opts(int32_t show_grid, int32_t wireframe);
void win_gl_begin_frame(
    float ex, float ey, float ez,
    float tx, float ty, float tz,
    int32_t w, int32_t h,
    float br, float bg, float bb
);
void win_gl_draw_triangles(const float* verts, int32_t vertex_count);
void win_gl_draw_marker(
    float x, float y, float z,
    float size,
    float r, float g, float b,
    float pulse
);
void win_gl_draw_ui(
    const WinGlUiState* st,
    const char* scene_name,
    const char* toast_text
);
void win_gl_end_frame(void);
int32_t win_gl_take_dropped_path(char* out, int32_t cap);
int32_t win_gl_open_file_dialog(char* out, int32_t cap);
int32_t win_gl_open_folder_dialog(char* out, int32_t cap);
int32_t win_gl_save_screenshot_bmp(const char* path);

#endif // WIN_GL_INTERNAL_H
