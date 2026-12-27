#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <objbase.h>
#include <GL/gl.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct WinGlInput {
    float dt_sec;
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
    int32_t triangle_count;
    int32_t marker_count;
    int32_t fps;
    float toast_alpha;
} WinGlUiState;

enum {
    UI_ACTION_NONE            = 0,
    UI_ACTION_OPEN_FILE       = 1,
    UI_ACTION_OPEN_FOLDER     = 2,
    UI_ACTION_LOAD_DEFAULT    = 3,
    UI_ACTION_RESET_CAM       = 4,
    UI_ACTION_TOGGLE_OPTIONS  = 5,
    UI_ACTION_FLOOR_ALL       = 6,
    UI_ACTION_FLOOR_1         = 7,
    UI_ACTION_FLOOR_2         = 8,
    UI_ACTION_TOGGLE_MARKERS  = 9,
    UI_ACTION_TOGGLE_GRID     = 10,
    UI_ACTION_TOGGLE_WIREFRAME= 11,
    UI_ACTION_TOGGLE_AUTOROT  = 12,
    UI_ACTION_TOGGLE_CONTROLS = 13,
    UI_ACTION_CAM_ISO         = 14,
    UI_ACTION_CAM_TOP         = 15,
    UI_ACTION_CAM_FRONT       = 16,
    UI_ACTION_SHOW_UI         = 17
};

typedef struct UiRect {
    float x;
    float y;
    float w;
    float h;
    int32_t action;
} UiRect;

#define MAX_UI_RECTS 32

static HWND g_hwnd = NULL;
static HDC g_hdc = NULL;
static HGLRC g_hglrc = NULL;
static int32_t g_running = 0;
static int32_t g_width = 1280;
static int32_t g_height = 720;
static int g_com_init = 0;

static int g_left_down = 0;
static int g_right_down = 0;
static int g_last_mx = 0;
static int g_last_my = 0;
static int g_mouse_x = -1000;
static int g_mouse_y = -1000;

static float g_drag_dx = 0.0f;
static float g_drag_dy = 0.0f;
static float g_pan_dx = 0.0f;
static float g_pan_dy = 0.0f;
static float g_wheel = 0.0f;
static int32_t g_floor_cmd = -1;
static int32_t g_toggle_markers = 0;
static int32_t g_toggle_hud = 0;
static int32_t g_reset_cam = 0;
static int32_t g_ui_action = UI_ACTION_NONE;

static int32_t g_show_grid = 1;
static int32_t g_wireframe = 0;

// Cached UI state for hit-testing in WndProc
static int32_t g_ui_visible = 1;
static int32_t g_options_visible = 1;
static UiRect g_ui_rects[MAX_UI_RECTS];
static int32_t g_ui_rect_count = 0;
static float g_panel_x = 0.0f;
static float g_panel_y = 38.0f;
static float g_panel_w = 260.0f;
static float g_panel_h = 524.0f;

// Drag-and-drop path buffer
static char g_dropped_path[1024];
static int32_t g_has_dropped_path = 0;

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

static GlFontAtlas g_font_title;
static GlFontAtlas g_font_ui;
static GlFontAtlas g_font_mono;

static LARGE_INTEGER g_qpc_freq;
static LARGE_INTEGER g_qpc_prev;
static int g_qpc_ready = 0;

static int g_class_registered = 0;
static const char* const kWindowClassName = "Blood3DAtlasWinGL";

static int win_gl_pt_in_rect(float mx, float my, float x, float y, float w, float h) {
    return (mx >= x && mx <= x + w && my >= y && my <= y + h) ? 1 : 0;
}

static int win_gl_point_in_ui(float mx, float my) {
    if (!g_ui_visible) {
        return win_gl_pt_in_rect(mx, my, 12.0f, 10.0f, 118.0f, 26.0f);
    }
    if (my <= 38.0f) {
        return 1;
    }
    if (g_options_visible) {
        if (win_gl_pt_in_rect(mx, my, g_panel_x, g_panel_y, g_panel_w, g_panel_h)) {
            return 1;
        }
    }
    return 0;
}

static int32_t win_gl_hit_test_ui(float mx, float my) {
    for (int32_t i = 0; i < g_ui_rect_count; ++i) {
        const UiRect* r = &g_ui_rects[i];
        if (win_gl_pt_in_rect(mx, my, r->x, r->y, r->w, r->h)) {
            return r->action;
        }
    }
    return UI_ACTION_NONE;
}

static LRESULT CALLBACK win_gl_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CLOSE:
            g_running = 0;
            return 0;
        case WM_DESTROY:
            g_running = 0;
            return 0;
        case WM_SIZE: {
            int32_t nw = (int32_t)LOWORD(lp);
            int32_t nh = (int32_t)HIWORD(lp);
            if (nw > 0) g_width = nw;
            if (nh > 0) g_height = nh;
            return 0;
        }
        case WM_DROPFILES: {
            HDROP hdrop = (HDROP)wp;
            UINT copied = DragQueryFileA(hdrop, 0, g_dropped_path, (UINT)sizeof(g_dropped_path));
            if (copied > 0) {
                g_dropped_path[sizeof(g_dropped_path) - 1] = '\0';
                g_has_dropped_path = 1;
            }
            DragFinish(hdrop);
            return 0;
        }
        case WM_KEYDOWN: {
            int is_repeat = ((lp & (1L << 30)) != 0);
            if (wp == VK_ESCAPE) {
                g_running = 0;
            } else if (!is_repeat) {
                if (wp == '0' || wp == VK_NUMPAD0) {
                    g_floor_cmd = 0;
                } else if (wp == '1' || wp == VK_NUMPAD1) {
                    g_floor_cmd = 1;
                } else if (wp == '2' || wp == VK_NUMPAD2) {
                    g_floor_cmd = 2;
                } else if (wp == 'M') {
                    g_toggle_markers = 1;
                } else if (wp == 'H') {
                    g_toggle_hud = 1;
                } else if (wp == 'R') {
                    g_reset_cam = 1;
                } else if (wp == 'O') {
                    g_ui_action = UI_ACTION_TOGGLE_OPTIONS;
                } else if (wp == 'G') {
                    g_ui_action = UI_ACTION_TOGGLE_GRID;
                } else if (wp == 'F') {
                    g_ui_action = UI_ACTION_TOGGLE_WIREFRAME;
                }
            }
            return 0;
        }
        case WM_LBUTTONDOWN: {
            int mx = (int)(int16_t)LOWORD(lp);
            int my = (int)(int16_t)HIWORD(lp);
            g_mouse_x = mx;
            g_mouse_y = my;
            if (win_gl_point_in_ui((float)mx, (float)my)) {
                int32_t act = win_gl_hit_test_ui((float)mx, (float)my);
                if (act != UI_ACTION_NONE) {
                    g_ui_action = act;
                }
                return 0;
            }
            g_left_down = 1;
            g_last_mx = mx;
            g_last_my = my;
            SetCapture(hwnd);
            return 0;
        }
        case WM_LBUTTONUP:
            g_left_down = 0;
            if (!g_right_down) ReleaseCapture();
            return 0;
        case WM_CAPTURECHANGED:
        case WM_KILLFOCUS:
            g_left_down = 0;
            g_right_down = 0;
            return 0;
        case WM_RBUTTONDOWN: {
            int mx = (int)(int16_t)LOWORD(lp);
            int my = (int)(int16_t)HIWORD(lp);
            g_mouse_x = mx;
            g_mouse_y = my;
            if (win_gl_point_in_ui((float)mx, (float)my)) {
                return 0;
            }
            g_right_down = 1;
            g_last_mx = mx;
            g_last_my = my;
            SetCapture(hwnd);
            return 0;
        }
        case WM_RBUTTONUP:
            g_right_down = 0;
            if (!g_left_down) ReleaseCapture();
            return 0;
        case WM_MOUSEMOVE: {
            int mx = (int)(int16_t)LOWORD(lp);
            int my = (int)(int16_t)HIWORD(lp);
            g_mouse_x = mx;
            g_mouse_y = my;
            int dx = mx - g_last_mx;
            int dy = my - g_last_my;
            g_last_mx = mx;
            g_last_my = my;
            if (g_left_down) {
                g_drag_dx += (float)dx;
                g_drag_dy += (float)dy;
            }
            if (g_right_down) {
                g_pan_dx += (float)dx;
                g_pan_dy += (float)dy;
            }
            return 0;
        }
        case WM_MOUSEWHEEL: {
            POINT pt;
            pt.x = (int)(int16_t)LOWORD(lp);
            pt.y = (int)(int16_t)HIWORD(lp);
            ScreenToClient(hwnd, &pt);
            if (win_gl_point_in_ui((float)pt.x, (float)pt.y)) {
                return 0;
            }
            short delta = (short)HIWORD(wp);
            g_wheel += (float)delta / 120.0f;
            return 0;
        }
        default:
            return DefWindowProcA(hwnd, msg, wp, lp);
    }
}

static void win_gl_setup_gl_state(void) {
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glShadeModel(GL_SMOOTH);
    glEnable(GL_NORMALIZE);
    glHint(GL_PERSPECTIVE_CORRECTION_HINT, GL_NICEST);

    glEnable(GL_LIGHTING);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);

    GLfloat global_amb[4] = {0.26f, 0.25f, 0.29f, 1.0f};
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, global_amb);
    glLightModeli(GL_LIGHT_MODEL_TWO_SIDE, GL_TRUE);

    // GL_LIGHT0: warm torch / sunlit key light
    glEnable(GL_LIGHT0);
    GLfloat l0_amb[4]  = {0.10f, 0.08f, 0.06f, 1.0f};
    GLfloat l0_diff[4] = {0.95f, 0.85f, 0.70f, 1.0f};
    GLfloat l0_spec[4] = {0.30f, 0.26f, 0.20f, 1.0f};
    glLightfv(GL_LIGHT0, GL_AMBIENT, l0_amb);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, l0_diff);
    glLightfv(GL_LIGHT0, GL_SPECULAR, l0_spec);

    // GL_LIGHT1: cool moonlight fill light
    glEnable(GL_LIGHT1);
    GLfloat l1_amb[4]  = {0.04f, 0.06f, 0.10f, 1.0f};
    GLfloat l1_diff[4] = {0.34f, 0.46f, 0.66f, 1.0f};
    GLfloat l1_spec[4] = {0.10f, 0.14f, 0.20f, 1.0f};
    glLightfv(GL_LIGHT1, GL_AMBIENT, l1_amb);
    glLightfv(GL_LIGHT1, GL_DIFFUSE, l1_diff);
    glLightfv(GL_LIGHT1, GL_SPECULAR, l1_spec);

    GLfloat mat_spec[4] = {0.16f, 0.16f, 0.18f, 1.0f};
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, mat_spec);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 24.0f);
}

static int win_gl_bake_font(
    GlFontAtlas* out,
    int pixel_height,
    int weight,
    const char* primary_face,
    const char* fallback_face
) {
    memset(out, 0, sizeof(*out));
    const int atlas_w = 512;
    const int atlas_h = 256;

    HDC mem_dc = CreateCompatibleDC(NULL);
    if (!mem_dc) return 0;

    BITMAPINFO bmi;
    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = atlas_w;
    bmi.bmiHeader.biHeight = -atlas_h; // top-down DIB
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* dib_bits = NULL;
    HBITMAP dib = CreateDIBSection(mem_dc, &bmi, DIB_RGB_COLORS, &dib_bits, NULL, 0);
    if (!dib || !dib_bits) {
        if (dib) DeleteObject(dib);
        DeleteDC(mem_dc);
        return 0;
    }

    HBITMAP old_bmp = (HBITMAP)SelectObject(mem_dc, dib);
    memset(dib_bits, 0, (size_t)atlas_w * (size_t)atlas_h * 4u);

    HFONT font = CreateFontA(
        -pixel_height, 0, 0, 0, weight, FALSE, FALSE, FALSE,
        ANSI_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, primary_face
    );
    HFONT old_font = font ? (HFONT)SelectObject(mem_dc, font) : NULL;

    // Check if primary face actually resolved; if not, try fallback
    char actual_face[64];
    actual_face[0] = '\0';
    GetTextFaceA(mem_dc, (int)sizeof(actual_face), actual_face);
    if (fallback_face && _stricmp(actual_face, primary_face) != 0) {
        if (old_font) SelectObject(mem_dc, old_font);
        if (font) DeleteObject(font);
        font = CreateFontA(
            -pixel_height, 0, 0, 0, weight, FALSE, FALSE, FALSE,
            ANSI_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
            ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, fallback_face
        );
        old_font = font ? (HFONT)SelectObject(mem_dc, font) : NULL;
    }

    SetBkMode(mem_dc, TRANSPARENT);
    SetTextColor(mem_dc, RGB(255, 255, 255));

    TEXTMETRICA tm;
    memset(&tm, 0, sizeof(tm));
    GetTextMetricsA(mem_dc, &tm);
    int line_h = tm.tmHeight > 0 ? tm.tmHeight : pixel_height;
    out->line_height = (float)line_h;

    int pen_x = 2;
    int pen_y = 2;
    int row_h = line_h + 4;

    for (int ch_code = 32; ch_code <= 126; ++ch_code) {
        char ch = (char)ch_code;
        SIZE sz;
        sz.cx = pixel_height / 2;
        sz.cy = line_h;
        GetTextExtentPoint32A(mem_dc, &ch, 1, &sz);

        int pad_x = 2;
        int pad_y = 1;
        int cell_w = (int)sz.cx + pad_x * 2;
        int cell_h = line_h + pad_y * 2;
        if (cell_w < 4) cell_w = 4;

        if (pen_x + cell_w + 2 > atlas_w) {
            pen_x = 2;
            pen_y += row_h;
        }
        if (pen_y + cell_h + 2 > atlas_h) {
            break;
        }

        TextOutA(mem_dc, pen_x + pad_x, pen_y + pad_y, &ch, 1);

        GlGlyph* g = &out->glyphs[ch_code - 32];
        g->u0 = (float)pen_x / (float)atlas_w;
        g->v0 = (float)pen_y / (float)atlas_h;
        g->u1 = (float)(pen_x + cell_w) / (float)atlas_w;
        g->v1 = (float)(pen_y + cell_h) / (float)atlas_h;
        g->w = (float)cell_w;
        g->h = (float)cell_h;
        g->xoff = (float)(-pad_x);
        g->yoff = (float)(-pad_y);
        g->advance = (float)sz.cx;

        pen_x += cell_w + 2;
    }

    GdiFlush();

    // Convert grayscale BGRA DIB into crisp white-with-alpha RGBA texture
    size_t px_count = (size_t)atlas_w * (size_t)atlas_h;
    uint8_t* rgba = (uint8_t*)malloc(px_count * 4u);
    if (rgba) {
        const uint8_t* src = (const uint8_t*)dib_bits;
        for (size_t i = 0; i < px_count; ++i) {
            uint8_t b = src[i * 4 + 0];
            uint8_t g = src[i * 4 + 1];
            uint8_t r = src[i * 4 + 2];
            uint8_t lum = r;
            if (g > lum) lum = g;
            if (b > lum) lum = b;
            // Subtle gamma lift for razor-crisp antialiased strokes on dark UI
            uint8_t alpha = 0;
            if (lum > 0) {
                float a = powf((float)lum / 255.0f, 0.80f);
                int ai = (int)(a * 255.0f + 0.5f);
                if (ai > 255) ai = 255;
                alpha = (uint8_t)ai;
            }
            rgba[i * 4 + 0] = 255u;
            rgba[i * 4 + 1] = 255u;
            rgba[i * 4 + 2] = 255u;
            rgba[i * 4 + 3] = alpha;
        }

        glGenTextures(1, &out->tex);
        glBindTexture(GL_TEXTURE_2D, out->tex);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, atlas_w, atlas_h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        glBindTexture(GL_TEXTURE_2D, 0);
        free(rgba);
    }

    if (old_font) SelectObject(mem_dc, old_font);
    if (font) DeleteObject(font);
    SelectObject(mem_dc, old_bmp);
    DeleteObject(dib);
    DeleteDC(mem_dc);
    return out->tex != 0 ? 1 : 0;
}

static void win_gl_free_font(GlFontAtlas* font) {
    if (font && font->tex != 0) {
        glDeleteTextures(1, &font->tex);
        font->tex = 0;
    }
}

static void win_gl_init_fonts(void) {
    win_gl_bake_font(&g_font_title, 17, FW_BOLD,     "Bahnschrift",   "Segoe UI");
    win_gl_bake_font(&g_font_ui,    14, FW_NORMAL,   "Bahnschrift",   "Segoe UI");
    win_gl_bake_font(&g_font_mono,  13, FW_NORMAL,   "Cascadia Mono", "Consolas");
}

void win_gl_close(void) {
    if (g_hglrc) {
        win_gl_free_font(&g_font_title);
        win_gl_free_font(&g_font_ui);
        win_gl_free_font(&g_font_mono);

        wglMakeCurrent(NULL, NULL);
        wglDeleteContext(g_hglrc);
        g_hglrc = NULL;
    }
    if (g_hdc && g_hwnd) {
        ReleaseDC(g_hwnd, g_hdc);
        g_hdc = NULL;
    }
    if (g_hwnd) {
        DestroyWindow(g_hwnd);
        g_hwnd = NULL;
    }
    if (g_com_init) {
        CoUninitialize();
        g_com_init = 0;
    }
    g_running = 0;
    g_left_down = 0;
    g_right_down = 0;
}

int32_t win_gl_open(int32_t width, int32_t height, const char* title) {
    if (g_hwnd) {
        win_gl_close();
    }

    HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (SUCCEEDED(hr)) {
        g_com_init = 1;
    }

    if (width < 64) width = 64;
    if (height < 64) height = 64;
    g_width = width;
    g_height = height;

    HINSTANCE hinst = GetModuleHandleA(NULL);
    if (!g_class_registered) {
        WNDCLASSA wc;
        memset(&wc, 0, sizeof(wc));
        wc.style = CS_OWNDC | CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = win_gl_wndproc;
        wc.hInstance = hinst;
        wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
        wc.lpszClassName = kWindowClassName;
        if (!RegisterClassA(&wc)) {
            if (GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
                win_gl_close();
                return 0;
            }
        }
        g_class_registered = 1;
    }

    DWORD style = WS_OVERLAPPEDWINDOW;
    RECT rc = {0, 0, width, height};
    AdjustWindowRect(&rc, style, FALSE);

    const char* win_title = (title && title[0] != '\0') ? title : "Blood 3D Atlas";
    g_hwnd = CreateWindowExA(
        0,
        kWindowClassName,
        win_title,
        style,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        rc.right - rc.left,
        rc.bottom - rc.top,
        NULL,
        NULL,
        hinst,
        NULL
    );
    if (!g_hwnd) {
        win_gl_close();
        return 0;
    }

    DragAcceptFiles(g_hwnd, TRUE);

    g_hdc = GetDC(g_hwnd);
    if (!g_hdc) {
        win_gl_close();
        return 0;
    }

    PIXELFORMATDESCRIPTOR pfd;
    memset(&pfd, 0, sizeof(pfd));
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.cDepthBits = 24;
    pfd.cStencilBits = 8;
    pfd.iLayerType = PFD_MAIN_PLANE;

    int pf = ChoosePixelFormat(g_hdc, &pfd);
    if (pf == 0 || !SetPixelFormat(g_hdc, pf, &pfd)) {
        win_gl_close();
        return 0;
    }

    g_hglrc = wglCreateContext(g_hdc);
    if (!g_hglrc || !wglMakeCurrent(g_hdc, g_hglrc)) {
        win_gl_close();
        return 0;
    }

    ShowWindow(g_hwnd, SW_SHOW);
    UpdateWindow(g_hwnd);

    RECT client_rc;
    if (GetClientRect(g_hwnd, &client_rc)) {
        int32_t cw = client_rc.right - client_rc.left;
        int32_t ch = client_rc.bottom - client_rc.top;
        if (cw > 0) g_width = cw;
        if (ch > 0) g_height = ch;
    }

    win_gl_setup_gl_state();
    win_gl_init_fonts();

    QueryPerformanceFrequency(&g_qpc_freq);
    QueryPerformanceCounter(&g_qpc_prev);
    g_qpc_ready = 1;

    g_drag_dx = 0.0f;
    g_drag_dy = 0.0f;
    g_pan_dx = 0.0f;
    g_pan_dy = 0.0f;
    g_wheel = 0.0f;
    g_floor_cmd = -1;
    g_toggle_markers = 0;
    g_toggle_hud = 0;
    g_reset_cam = 0;
    g_ui_action = UI_ACTION_NONE;
    g_has_dropped_path = 0;
    g_dropped_path[0] = '\0';
    g_running = 1;

    return 1;
}

int32_t win_gl_poll(WinGlInput* out) {
    MSG msg;
    while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            g_running = 0;
        }
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    float dt = 1.0f / 60.0f;
    if (g_qpc_ready && g_qpc_freq.QuadPart > 0) {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        double elapsed = (double)(now.QuadPart - g_qpc_prev.QuadPart) / (double)g_qpc_freq.QuadPart;
        g_qpc_prev = now;
        if (elapsed < 0.0001) elapsed = 0.0001;
        if (elapsed > 0.1) elapsed = 0.1;
        dt = (float)elapsed;
    }

    uint32_t keys = 0;
    if (g_hwnd && GetForegroundWindow() == g_hwnd) {
        if (GetAsyncKeyState('W') & 0x8000) keys |= 1u;
        if (GetAsyncKeyState('S') & 0x8000) keys |= 2u;
        if (GetAsyncKeyState('A') & 0x8000) keys |= 4u;
        if (GetAsyncKeyState('D') & 0x8000) keys |= 8u;
        if (GetAsyncKeyState('Q') & 0x8000) keys |= 16u;
        if (GetAsyncKeyState('E') & 0x8000) keys |= 32u;
        if (GetAsyncKeyState(VK_SHIFT) & 0x8000) keys |= 64u;
    }

    if (out) {
        out->dt_sec = dt;
        out->drag_dx = g_drag_dx;
        out->drag_dy = g_drag_dy;
        out->pan_dx = g_pan_dx;
        out->pan_dy = g_pan_dy;
        out->wheel = g_wheel;
        out->key_mask = keys;
        out->floor_cmd = g_floor_cmd;
        out->toggle_markers = g_toggle_markers;
        out->toggle_hud = g_toggle_hud;
        out->reset_cam = g_reset_cam;
        out->ui_action = g_ui_action;
        out->width = g_width;
        out->height = g_height;
    }

    g_drag_dx = 0.0f;
    g_drag_dy = 0.0f;
    g_pan_dx = 0.0f;
    g_pan_dy = 0.0f;
    g_wheel = 0.0f;
    g_floor_cmd = -1;
    g_toggle_markers = 0;
    g_toggle_hud = 0;
    g_reset_cam = 0;
    g_ui_action = UI_ACTION_NONE;

    return g_running;
}

void win_gl_set_render_opts(int32_t show_grid, int32_t wireframe) {
    g_show_grid = show_grid ? 1 : 0;
    g_wireframe = wireframe ? 1 : 0;
}

static void win_gl_set_perspective(float fovy_deg, float aspect, float znear, float zfar) {
    const float pi = 3.14159265358979323846f;
    float f = 1.0f / tanf((fovy_deg * 0.5f) * (pi / 180.0f));
    float m[16];
    memset(m, 0, sizeof(m));
    m[0]  = f / aspect;
    m[5]  = f;
    m[10] = (zfar + znear) / (znear - zfar);
    m[11] = -1.0f;
    m[14] = (2.0f * zfar * znear) / (znear - zfar);
    glLoadMatrixf(m);
}

static void win_gl_set_lookat(float ex, float ey, float ez, float tx, float ty, float tz) {
    float fx = tx - ex;
    float fy = ty - ey;
    float fz = tz - ez;
    float flen = sqrtf(fx * fx + fy * fy + fz * fz);
    if (flen < 1e-6f) {
        fx = 0.0f; fy = 0.0f; fz = -1.0f;
    } else {
        fx /= flen; fy /= flen; fz /= flen;
    }

    float ux = 0.0f, uy = 1.0f, uz = 0.0f;
    float rx = fy * uz - fz * uy;
    float ry = fz * ux - fx * uz;
    float rz = fx * uy - fy * ux;
    float rlen = sqrtf(rx * rx + ry * ry + rz * rz);
    if (rlen < 1e-6f) {
        ux = 0.0f; uy = 0.0f; uz = 1.0f;
        rx = fy * uz - fz * uy;
        ry = fz * ux - fx * uz;
        rz = fx * uy - fy * ux;
        rlen = sqrtf(rx * rx + ry * ry + rz * rz);
    }
    rx /= rlen; ry /= rlen; rz /= rlen;

    float tux = ry * fz - rz * fy;
    float tuy = rz * fx - rx * fz;
    float tuz = rx * fy - ry * fx;

    float m[16];
    m[0]  = rx;   m[4]  = ry;   m[8]  = rz;   m[12] = -(rx * ex + ry * ey + rz * ez);
    m[1]  = tux;  m[5]  = tuy;  m[9]  = tuz;  m[13] = -(tux * ex + tuy * ey + tuz * ez);
    m[2]  = -fx;  m[6]  = -fy;  m[10] = -fz;  m[14] =  (fx * ex + fy * ey + fz * ez);
    m[3]  = 0.0f; m[7]  = 0.0f; m[11] = 0.0f; m[15] = 1.0f;
    glLoadMatrixf(m);
}

static void win_gl_draw_grid(void) {
    glDisable(GL_LIGHTING);
    glLineWidth(1.0f);
    glBegin(GL_LINES);
    const float y = -0.02f;
    const float extent = 28.0f;
    const float step = 2.0f;
    for (float p = -extent; p <= extent + 0.001f; p += step) {
        if (fabsf(p) < 0.01f) {
            glColor3f(0.24f, 0.28f, 0.36f);
        } else {
            glColor3f(0.14f, 0.16f, 0.21f);
        }
        glVertex3f(p, y, -extent);
        glVertex3f(p, y,  extent);
        glVertex3f(-extent, y, p);
        glVertex3f( extent, y, p);
    }
    glEnd();
    glEnable(GL_LIGHTING);
}

void win_gl_begin_frame(
    float ex, float ey, float ez,
    float tx, float ty, float tz,
    int32_t w, int32_t h,
    float br, float bg, float bb
) {
    if (w <= 0) w = g_width > 0 ? g_width : 1280;
    if (h <= 0) h = g_height > 0 ? g_height : 720;

    glViewport(0, 0, w, h);
    glClearColor(br, bg, bb, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    float dx = ex - tx;
    float dy = ey - ty;
    float dz = ez - tz;
    float dist = sqrtf(dx * dx + dy * dy + dz * dz);
    if (dist < 0.01f) dist = 0.01f;
    float zfar = fmaxf(20.0f, dist * 20.0f);
    float znear = fmaxf(0.001f, dist * 0.002f);
    if (znear < zfar / 50000.0f) {
        znear = zfar / 50000.0f;
    }

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    float aspect = (float)w / (float)h;
    win_gl_set_perspective(50.0f, aspect, znear, zfar);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    win_gl_set_lookat(ex, ey, ez, tx, ty, tz);

    GLfloat l0_pos[4] = {0.55f, 0.85f, 0.45f, 0.0f};
    GLfloat l1_pos[4] = {-0.65f, 0.40f, -0.55f, 0.0f};
    glLightfv(GL_LIGHT0, GL_POSITION, l0_pos);
    glLightfv(GL_LIGHT1, GL_POSITION, l1_pos);

    if (g_show_grid) {
        win_gl_draw_grid();
    }
}

void win_gl_draw_triangles(const float* verts, int32_t vertex_count) {
    if (!verts || vertex_count <= 0) {
        return;
    }
    const GLsizei stride = (GLsizei)(9 * sizeof(float));
    glPolygonMode(GL_FRONT_AND_BACK, g_wireframe ? GL_LINE : GL_FILL);
    glEnable(GL_LIGHTING);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_NORMAL_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);

    glVertexPointer(3, GL_FLOAT, stride, verts);
    glNormalPointer(GL_FLOAT, stride, verts + 3);
    glColorPointer(3, GL_FLOAT, stride, verts + 6);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)vertex_count);

    glDisableClientState(GL_COLOR_ARRAY);
    glDisableClientState(GL_NORMAL_ARRAY);
    glDisableClientState(GL_VERTEX_ARRAY);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
}

void win_gl_draw_marker(
    float x, float y, float z,
    float size,
    float r, float g, float b,
    float pulse
) {
    if (size <= 0.0f) size = 0.5f;
    float bob = sinf(pulse * 3.0f) * (size * 0.18f);
    float scale = size * (0.92f + 0.12f * sinf(pulse * 4.5f));
    float angle_deg = pulse * 70.0f;

    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glDepthMask(GL_FALSE);
    glLineWidth(2.5f);
    glBegin(GL_LINES);
    glColor4f(r, g, b, 0.85f);
    glVertex3f(x, y - size * 0.8f, z);
    glColor4f(r, g, b, 0.05f);
    glVertex3f(x, y + size * 4.5f, z);
    glEnd();

    glLineWidth(1.5f);
    glBegin(GL_LINE_LOOP);
    glColor4f(r, g, b, 0.65f);
    const int segs = 20;
    const float two_pi = 6.28318530718f;
    float ring_r = size * (0.85f + 0.15f * sinf(pulse * 3.5f));
    for (int i = 0; i < segs; ++i) {
        float a = two_pi * (float)i / (float)segs;
        glVertex3f(x + cosf(a) * ring_r, y - size * 0.75f, z + sinf(a) * ring_r);
    }
    glEnd();
    glDepthMask(GL_TRUE);

    glPushMatrix();
    glTranslatef(x, y + bob, z);
    glRotatef(angle_deg, 0.0f, 1.0f, 0.0f);

    float h = scale * 1.15f;
    float w = scale * 0.65f;

    float top[3] = {0.0f, h, 0.0f};
    float bot[3] = {0.0f, -h, 0.0f};
    float ring[4][3] = {
        { w, 0.0f,  0.0f},
        {0.0f, 0.0f,  w},
        {-w, 0.0f,  0.0f},
        {0.0f, 0.0f, -w}
    };

    glBegin(GL_TRIANGLES);
    for (int i = 0; i < 4; ++i) {
        int next = (i + 1) & 3;
        float shade_top = (i & 1) ? 1.0f : 0.85f;
        float shade_bot = (i & 1) ? 0.68f : 0.55f;

        glColor4f(r * shade_top, g * shade_top, b * shade_top, 0.96f);
        glVertex3fv(top);
        glVertex3fv(ring[i]);
        glVertex3fv(ring[next]);

        glColor4f(r * shade_bot, g * shade_bot, b * shade_bot, 0.96f);
        glVertex3fv(bot);
        glVertex3fv(ring[next]);
        glVertex3fv(ring[i]);
    }
    glEnd();

    glLineWidth(1.5f);
    glColor4f(
        fminf(1.0f, r + 0.35f),
        fminf(1.0f, g + 0.35f),
        fminf(1.0f, b + 0.35f),
        0.95f
    );
    glBegin(GL_LINES);
    for (int i = 0; i < 4; ++i) {
        int next = (i + 1) & 3;
        glVertex3fv(top);     glVertex3fv(ring[i]);
        glVertex3fv(bot);     glVertex3fv(ring[i]);
        glVertex3fv(ring[i]); glVertex3fv(ring[next]);
    }
    glEnd();

    glPopMatrix();

    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}

// --- 2D UI Helpers ---

static void ui_fill_rect(float x, float y, float w, float h, float r, float g, float b, float a) {
    glColor4f(r, g, b, a);
    glBegin(GL_QUADS);
    glVertex2f(x,     y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x,     y + h);
    glEnd();
}

static void ui_stroke_rect(float x, float y, float w, float h, float r, float g, float b, float a) {
    glLineWidth(1.0f);
    glColor4f(r, g, b, a);
    glBegin(GL_LINE_LOOP);
    glVertex2f(x + 0.5f,     y + 0.5f);
    glVertex2f(x + w - 0.5f, y + 0.5f);
    glVertex2f(x + w - 0.5f, y + h - 0.5f);
    glVertex2f(x + 0.5f,     y + h - 0.5f);
    glEnd();
}

static void ui_hline(float x1, float x2, float y, float r, float g, float b, float a) {
    glLineWidth(1.0f);
    glColor4f(r, g, b, a);
    glBegin(GL_LINES);
    glVertex2f(x1, y + 0.5f);
    glVertex2f(x2, y + 0.5f);
    glEnd();
}

static float font_measure_text(const GlFontAtlas* font, const char* text) {
    if (!font || font->tex == 0 || !text) return 0.0f;
    float w = 0.0f;
    for (const unsigned char* p = (const unsigned char*)text; *p; ++p) {
        unsigned char c = *p;
        if (c >= 32 && c <= 126) {
            w += font->glyphs[c - 32].advance;
        }
    }
    return w;
}

static void font_truncate_ellipsis(
    const GlFontAtlas* font,
    const char* src,
    float max_w,
    char* out,
    size_t out_cap
) {
    if (!out || out_cap == 0) return;
    out[0] = '\0';
    if (!src || src[0] == '\0' || max_w <= 0.0f) return;

    if (!font || font->tex == 0 || font_measure_text(font, src) <= max_w) {
        snprintf(out, out_cap, "%s", src);
        return;
    }

    float dots_w = font_measure_text(font, "...");
    if (dots_w >= max_w || out_cap <= 4) {
        snprintf(out, out_cap, "...");
        return;
    }

    float budget = max_w - dots_w;
    float acc = 0.0f;
    size_t i = 0;
    size_t max_chars = out_cap - 4;
    while (src[i] != '\0' && i < max_chars) {
        unsigned char c = (unsigned char)src[i];
        float adv = (c >= 32 && c <= 126) ? font->glyphs[c - 32].advance : 0.0f;
        if (acc + adv > budget) {
            break;
        }
        out[i] = src[i];
        acc += adv;
        i++;
    }
    out[i] = '.';
    out[i + 1] = '.';
    out[i + 2] = '.';
    out[i + 3] = '\0';
}

static void ui_draw_text(const GlFontAtlas* font, float x, float y, const char* text) {
    if (!font || font->tex == 0 || !text || text[0] == '\0') return;

    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, font->tex);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);

    float pen_x = floorf(x + 0.5f);
    float pen_y = floorf(y + 0.5f);

    glBegin(GL_QUADS);
    for (const unsigned char* p = (const unsigned char*)text; *p; ++p) {
        unsigned char c = *p;
        if (c < 32 || c > 126) continue;
        const GlGlyph* g = &font->glyphs[c - 32];
        float x0 = pen_x + g->xoff;
        float y0 = pen_y + g->yoff;
        float x1 = x0 + g->w;
        float y1 = y0 + g->h;

        glTexCoord2f(g->u0, g->v0); glVertex2f(x0, y0);
        glTexCoord2f(g->u1, g->v0); glVertex2f(x1, y0);
        glTexCoord2f(g->u1, g->v1); glVertex2f(x1, y1);
        glTexCoord2f(g->u0, g->v1); glVertex2f(x0, y1);

        pen_x += g->advance;
    }
    glEnd();

    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_TEXTURE_2D);
}

static void ui_register_rect(float x, float y, float w, float h, int32_t action) {
    if (g_ui_rect_count < MAX_UI_RECTS) {
        UiRect* r = &g_ui_rects[g_ui_rect_count++];
        r->x = x;
        r->y = y;
        r->w = w;
        r->h = h;
        r->action = action;
    }
}

static void ui_draw_button(
    float x, float y, float w, float h,
    const char* label,
    int32_t action,
    int active
) {
    ui_register_rect(x, y, w, h, action);
    int hovered = win_gl_pt_in_rect((float)g_mouse_x, (float)g_mouse_y, x, y, w, h);

    if (active) {
        ui_fill_rect(x, y, w, h, 0.72f, 0.24f, 0.20f, 0.92f);
        ui_stroke_rect(x, y, w, h, 0.95f, 0.72f, 0.36f, 0.95f);
    } else if (hovered) {
        ui_fill_rect(x, y, w, h, 0.20f, 0.24f, 0.34f, 0.92f);
        ui_stroke_rect(x, y, w, h, 0.65f, 0.74f, 0.90f, 0.75f);
    } else {
        ui_fill_rect(x, y, w, h, 0.12f, 0.14f, 0.20f, 0.88f);
        ui_stroke_rect(x, y, w, h, 0.34f, 0.40f, 0.52f, 0.55f);
    }

    const GlFontAtlas* font = &g_font_ui;
    if (active) {
        glColor4f(1.0f, 0.97f, 0.90f, 1.0f);
    } else if (hovered) {
        glColor4f(0.98f, 0.99f, 1.0f, 1.0f);
    } else {
        glColor4f(0.86f, 0.90f, 0.96f, 0.98f);
    }

    float tw = font_measure_text(font, label);
    float tx = x + (w - tw) * 0.5f;
    if (tx < x + 6.0f) tx = x + 6.0f;
    float ty = y + (h - font->line_height) * 0.5f;
    ui_draw_text(font, tx, ty, label);
}

static void ui_draw_toggle_row(
    float x, float y, float w, float h,
    const char* label,
    int32_t action,
    int on
) {
    ui_register_rect(x, y, w, h, action);
    int hovered = win_gl_pt_in_rect((float)g_mouse_x, (float)g_mouse_y, x, y, w, h);

    if (hovered) {
        ui_fill_rect(x, y, w, h, 0.18f, 0.21f, 0.30f, 0.80f);
    } else {
        ui_fill_rect(x, y, w, h, 0.09f, 0.11f, 0.16f, 0.55f);
    }

    const GlFontAtlas* ui_f = &g_font_ui;
    const GlFontAtlas* mono_f = &g_font_mono;

    glColor4f(0.86f, 0.90f, 0.96f, 0.96f);
    ui_draw_text(ui_f, x + 8.0f, y + (h - ui_f->line_height) * 0.5f, label);

    float pill_w = 38.0f;
    float pill_h = 18.0f;
    float pill_x = x + w - pill_w - 6.0f;
    float pill_y = y + (h - pill_h) * 0.5f;
    if (on) {
        ui_fill_rect(pill_x, pill_y, pill_w, pill_h, 0.18f, 0.56f, 0.36f, 0.92f);
        ui_stroke_rect(pill_x, pill_y, pill_w, pill_h, 0.36f, 0.85f, 0.56f, 0.85f);
        glColor4f(0.95f, 1.0f, 0.97f, 1.0f);
        float pw_txt = font_measure_text(mono_f, "ON");
        ui_draw_text(mono_f, pill_x + (pill_w - pw_txt) * 0.5f, pill_y + (pill_h - mono_f->line_height) * 0.5f, "ON");
    } else {
        ui_fill_rect(pill_x, pill_y, pill_w, pill_h, 0.18f, 0.20f, 0.26f, 0.85f);
        ui_stroke_rect(pill_x, pill_y, pill_w, pill_h, 0.36f, 0.40f, 0.50f, 0.60f);
        glColor4f(0.64f, 0.68f, 0.78f, 0.90f);
        float pw_txt = font_measure_text(mono_f, "OFF");
        ui_draw_text(mono_f, pill_x + (pill_w - pw_txt) * 0.5f, pill_y + (pill_h - mono_f->line_height) * 0.5f, "OFF");
    }
}

void win_gl_draw_ui(
    const WinGlUiState* st,
    const char* scene_name,
    const char* toast_text
) {
    if (!st) return;

    int32_t w = st->width > 0 ? st->width : (g_width > 0 ? g_width : 1280);
    int32_t h = st->height > 0 ? st->height : (g_height > 0 ? g_height : 720);

    g_ui_visible = st->show_ui ? 1 : 0;
    g_options_visible = st->show_options ? 1 : 0;
    g_ui_rect_count = 0;

    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_LINE_BIT | GL_TEXTURE_BIT | GL_POLYGON_BIT | GL_SCISSOR_BIT);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0.0, (double)w, (double)h, 0.0, -1.0, 1.0);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    const GlFontAtlas* title_font = &g_font_title;
    const GlFontAtlas* ui_font    = &g_font_ui;
    const GlFontAtlas* mono_font  = &g_font_mono;

    if (!st->show_ui) {
        ui_draw_button(12.0f, 10.0f, 118.0f, 26.0f, "H: Show UI", UI_ACTION_SHOW_UI, 0);
    } else {
        // === 1. TOP TOOLBAR (full width, 38px tall) ===
        const float tb_h = 38.0f;
        ui_fill_rect(0.0f, 0.0f, (float)w, tb_h, 0.063f, 0.071f, 0.102f, 0.90f);
        ui_fill_rect(0.0f, 0.0f, (float)w, 2.0f, 0.90f, 0.68f, 0.30f, 0.85f);
        ui_hline(0.0f, (float)w, tb_h - 1.0f, 0.32f, 0.38f, 0.50f, 0.55f);

        // Left: Title (reserve space so toolbar buttons never collide with title)
        const char* app_title = "BLOOD 3D ATLAS";
        float title_w = font_measure_text(title_font, app_title);
        float max_title_w = (float)w - 110.0f;
        if (max_title_w < 40.0f) max_title_w = 40.0f;
        char title_buf[32];
        font_truncate_ellipsis(title_font, app_title, max_title_w, title_buf, sizeof(title_buf));
        title_w = font_measure_text(title_font, title_buf);

        glColor4f(0.98f, 0.84f, 0.52f, 1.0f);
        ui_draw_text(title_font, 14.0f, (tb_h - title_font->line_height) * 0.5f + 1.0f, title_buf);

        // Right: Toolbar buttons (always keep Options; draw optional buttons only if they clear the title)
        float min_btn_x = 14.0f + title_w + 12.0f;
        float bx = (float)w - 10.0f;
        const float by = 6.0f;
        const float bh = 26.0f;
        const float gap = 6.0f;

        bx -= 78.0f;
        if (bx < 4.0f) bx = 4.0f;
        ui_draw_button(bx, by, 78.0f, bh, "Options", UI_ACTION_TOGGLE_OPTIONS, st->show_options != 0);
        float toolbar_buttons_left = bx;

        if (bx - (66.0f + gap) >= min_btn_x) {
            bx -= (66.0f + gap);
            ui_draw_button(bx, by, 66.0f, bh, "Reset", UI_ACTION_RESET_CAM, 0);
            toolbar_buttons_left = bx;
        }
        if (bx - (74.0f + gap) >= min_btn_x) {
            bx -= (74.0f + gap);
            ui_draw_button(bx, by, 74.0f, bh, "Default", UI_ACTION_LOAD_DEFAULT, 0);
            toolbar_buttons_left = bx;
        }
        if (bx - (100.0f + gap) >= min_btn_x) {
            bx -= (100.0f + gap);
            ui_draw_button(bx, by, 100.0f, bh, "Open Folder", UI_ACTION_OPEN_FOLDER, 0);
            toolbar_buttons_left = bx;
        }
        if (bx - (86.0f + gap) >= min_btn_x) {
            bx -= (86.0f + gap);
            ui_draw_button(bx, by, 86.0f, bh, "Open File", UI_ACTION_OPEN_FILE, 0);
            toolbar_buttons_left = bx;
        }

        // Dynamic truncated Scene name badge in remaining space between title and leftmost button
        const char* sname = (scene_name && scene_name[0] != '\0') ? scene_name : "KayKit Dungeon";
        float badge_x = 14.0f + title_w + 14.0f;
        float avail_badge_w = toolbar_buttons_left - badge_x - 10.0f;
        if (avail_badge_w >= 54.0f) {
            float max_txt_w = avail_badge_w - 16.0f;
            if (max_txt_w > 260.0f) max_txt_w = 260.0f;
            char badge_buf[96];
            font_truncate_ellipsis(mono_font, sname, max_txt_w, badge_buf, sizeof(badge_buf));
            float badge_txt_w = font_measure_text(mono_font, badge_buf);
            float badge_w = badge_txt_w + 16.0f;
            if (badge_w > avail_badge_w) badge_w = avail_badge_w;
            ui_fill_rect(badge_x, 8.0f, badge_w, 22.0f, 0.13f, 0.16f, 0.24f, 0.90f);
            ui_stroke_rect(badge_x, 8.0f, badge_w, 22.0f, 0.38f, 0.45f, 0.60f, 0.50f);
            glColor4f(0.84f, 0.90f, 0.98f, 0.95f);
            ui_draw_text(mono_font, badge_x + (badge_w - badge_txt_w) * 0.5f, 8.0f + (22.0f - mono_font->line_height) * 0.5f, badge_buf);
        }

        // === 2. RIGHT-HAND OPTIONS PANEL (260px wide, responsive vertical spacing + scissor clip) ===
        const float pw = 260.0f;
        if (st->show_options) {
            const float px = (float)w - pw;
            const float py = tb_h;
            const int compact = (h < 630) ? 1 : 0;
            const int ultra_compact = (h < 520) ? 1 : 0;
            const int show_tip = (h >= 510) ? 1 : 0;

            const float pad_x = 12.0f;
            const float pad_top = ultra_compact ? 5.0f : (compact ? 7.0f : 10.0f);
            const float pad_bot = ultra_compact ? 6.0f : (compact ? 8.0f : 11.0f);
            const float btn_h = ultra_compact ? 19.0f : (compact ? 21.0f : 26.0f);
            const float btn_gap = ultra_compact ? 2.0f : (compact ? 3.0f : 5.0f);
            const float row_h = ultra_compact ? 18.0f : (compact ? 20.0f : 24.0f);
            const float row_gap = ultra_compact ? 1.0f : 2.0f;
            const float hdr_line_gap = compact ? 2.0f : 3.0f;
            const float hdr_after_gap = ultra_compact ? 3.0f : (compact ? 4.0f : 7.0f);
            const float sec_gap = ultra_compact ? 4.0f : (compact ? 6.0f : 11.0f);
            const float info_gap = ultra_compact ? 1.0f : (compact ? 2.0f : 3.0f);
            const float ui_lh = ui_font->line_height > 1.0f ? ui_font->line_height : 14.0f;
            const float mono_lh = mono_font->line_height > 1.0f ? mono_font->line_height : 13.0f;
            const float hdr_h = ui_lh + hdr_line_gap + hdr_after_gap;

            // Compute exact required panel height so INFO is never clipped
            float ph = pad_top;
            ph += hdr_h + 3.0f * btn_h + 2.0f * btn_gap + (show_tip ? ((compact ? 2.0f : 4.0f) + mono_lh) : 0.0f) + sec_gap; // SCENE
            ph += hdr_h + btn_h + sec_gap;                                                                                    // FLOORS
            ph += hdr_h + 5.0f * row_h + 4.0f * row_gap + sec_gap;                                                            // DISPLAY
            ph += hdr_h + 2.0f * btn_h + btn_gap + sec_gap;                                                                   // CAMERA PRESETS
            ph += hdr_h + 3.0f * mono_lh + 2.0f * info_gap + pad_bot;                                                         // INFO
            if (py + ph > (float)h) {
                ph = (float)h - py;
            }
            if (ph < 16.0f) ph = 16.0f;

            g_panel_x = px;
            g_panel_y = py;
            g_panel_w = pw;
            g_panel_h = ph;

            ui_fill_rect(px, py, pw, ph, 0.055f, 0.063f, 0.094f, 0.88f);
            ui_stroke_rect(px, py, pw, ph, 0.30f, 0.36f, 0.48f, 0.50f);

            // Scissor-clip all panel contents strictly inside the panel border
            float panel_bottom = py + ph - 2.0f;
            GLint sc_x = (GLint)(px + 1.0f);
            GLint sc_y = (GLint)((float)h - (py + ph - 1.0f));
            GLsizei sc_w = (GLsizei)(pw - 2.0f);
            GLsizei sc_h = (GLsizei)(ph - 2.0f);
            if (sc_x < 0) sc_x = 0;
            if (sc_y < 0) sc_y = 0;
            if (sc_w > 0 && sc_h > 0) {
                glEnable(GL_SCISSOR_TEST);
                glScissor(sc_x, sc_y, sc_w, sc_h);
            }

            const float inner_x = px + pad_x;
            const float inner_w = pw - pad_x * 2.0f;
            float cy = py + pad_top;

            // -- SECTION: SCENE --
            if (cy + ui_lh <= panel_bottom) {
                glColor4f(0.95f, 0.78f, 0.42f, 0.98f);
                ui_draw_text(ui_font, inner_x, cy, "SCENE");
                cy += ui_lh + hdr_line_gap;
                ui_hline(inner_x, inner_x + inner_w, cy, 0.34f, 0.40f, 0.54f, 0.40f);
                cy += hdr_after_gap;
            }
            if (cy + btn_h <= panel_bottom) {
                ui_draw_button(inner_x, cy, inner_w, btn_h, "Open .OBJ / atlas.json", UI_ACTION_OPEN_FILE, 0);
            }
            cy += btn_h + btn_gap;
            if (cy + btn_h <= panel_bottom) {
                ui_draw_button(inner_x, cy, inner_w, btn_h, "Open Folder...", UI_ACTION_OPEN_FOLDER, 0);
            }
            cy += btn_h + btn_gap;
            if (cy + btn_h <= panel_bottom) {
                ui_draw_button(inner_x, cy, inner_w, btn_h, "Built-in Dungeon", UI_ACTION_LOAD_DEFAULT, 0);
            }
            cy += btn_h;
            if (show_tip) {
                cy += (compact ? 2.0f : 4.0f);
                if (cy + mono_lh <= panel_bottom) {
                    glColor4f(0.56f, 0.62f, 0.74f, 0.85f);
                    ui_draw_text(mono_font, inner_x + 2.0f, cy, "Tip: Drag & drop files here");
                }
                cy += mono_lh;
            }
            cy += sec_gap;

            // -- SECTION: FLOORS --
            if (cy + ui_lh <= panel_bottom) {
                glColor4f(0.95f, 0.78f, 0.42f, 0.98f);
                ui_draw_text(ui_font, inner_x, cy, "FLOORS");
                cy += ui_lh + hdr_line_gap;
                ui_hline(inner_x, inner_x + inner_w, cy, 0.34f, 0.40f, 0.54f, 0.40f);
                cy += hdr_after_gap;
            }
            if (cy + btn_h <= panel_bottom) {
                float seg_gap = 6.0f;
                float seg_w = (inner_w - seg_gap * 2.0f) / 3.0f;
                ui_draw_button(inner_x, cy, seg_w, btn_h, "All", UI_ACTION_FLOOR_ALL, st->floor_filter == 0);
                ui_draw_button(inner_x + seg_w + seg_gap, cy, seg_w, btn_h, "1", UI_ACTION_FLOOR_1, st->floor_filter == 1);
                ui_draw_button(inner_x + (seg_w + seg_gap) * 2.0f, cy, seg_w, btn_h, "2", UI_ACTION_FLOOR_2, st->floor_filter == 2);
            }
            cy += btn_h + sec_gap;

            // -- SECTION: DISPLAY --
            if (cy + ui_lh <= panel_bottom) {
                glColor4f(0.95f, 0.78f, 0.42f, 0.98f);
                ui_draw_text(ui_font, inner_x, cy, "DISPLAY");
                cy += ui_lh + hdr_line_gap;
                ui_hline(inner_x, inner_x + inner_w, cy, 0.34f, 0.40f, 0.54f, 0.40f);
                cy += hdr_after_gap;
            }
            if (cy + row_h <= panel_bottom) {
                ui_draw_toggle_row(inner_x, cy, inner_w, row_h, "3D Markers", UI_ACTION_TOGGLE_MARKERS, st->markers_on != 0);
            }
            cy += row_h + row_gap;
            if (cy + row_h <= panel_bottom) {
                ui_draw_toggle_row(inner_x, cy, inner_w, row_h, "Floor Grid", UI_ACTION_TOGGLE_GRID, st->show_grid != 0);
            }
            cy += row_h + row_gap;
            if (cy + row_h <= panel_bottom) {
                ui_draw_toggle_row(inner_x, cy, inner_w, row_h, "Wireframe", UI_ACTION_TOGGLE_WIREFRAME, st->wireframe != 0);
            }
            cy += row_h + row_gap;
            if (cy + row_h <= panel_bottom) {
                ui_draw_toggle_row(inner_x, cy, inner_w, row_h, "Auto-Rotate", UI_ACTION_TOGGLE_AUTOROT, st->auto_rotate != 0);
            }
            cy += row_h + row_gap;
            if (cy + row_h <= panel_bottom) {
                ui_draw_toggle_row(inner_x, cy, inner_w, row_h, "Controls Bar", UI_ACTION_TOGGLE_CONTROLS, st->show_controls != 0);
            }
            cy += row_h + sec_gap;

            // -- SECTION: CAMERA PRESETS --
            if (cy + ui_lh <= panel_bottom) {
                glColor4f(0.95f, 0.78f, 0.42f, 0.98f);
                ui_draw_text(ui_font, inner_x, cy, "CAMERA PRESETS");
                cy += ui_lh + hdr_line_gap;
                ui_hline(inner_x, inner_x + inner_w, cy, 0.34f, 0.40f, 0.54f, 0.40f);
                cy += hdr_after_gap;
            }
            float half_w = (inner_w - 6.0f) * 0.5f;
            if (cy + btn_h <= panel_bottom) {
                ui_draw_button(inner_x, cy, half_w, btn_h, "Isometric", UI_ACTION_CAM_ISO, 0);
                ui_draw_button(inner_x + half_w + 6.0f, cy, half_w, btn_h, "Top-Down", UI_ACTION_CAM_TOP, 0);
            }
            cy += btn_h + btn_gap;
            if (cy + btn_h <= panel_bottom) {
                ui_draw_button(inner_x, cy, half_w, btn_h, "Front", UI_ACTION_CAM_FRONT, 0);
                ui_draw_button(inner_x + half_w + 6.0f, cy, half_w, btn_h, "Reset", UI_ACTION_RESET_CAM, 0);
            }
            cy += btn_h + sec_gap;

            // -- SECTION: INFO --
            if (cy + ui_lh <= panel_bottom) {
                glColor4f(0.95f, 0.78f, 0.42f, 0.98f);
                ui_draw_text(ui_font, inner_x, cy, "INFO");
                cy += ui_lh + hdr_line_gap;
                ui_hline(inner_x, inner_x + inner_w, cy, 0.34f, 0.40f, 0.54f, 0.40f);
                cy += hdr_after_gap;
            }

            char info1_raw[160];
            char info1[160];
            char info2[80];
            char info3[80];
            snprintf(info1_raw, sizeof(info1_raw), "Scene: %s", sname);
            font_truncate_ellipsis(mono_font, info1_raw, inner_w, info1, sizeof(info1));
            snprintf(info2, sizeof(info2), "Triangles: %d", st->triangle_count);
            snprintf(info3, sizeof(info3), "Markers: %d  |  FPS: %d", st->marker_count, st->fps);

            glColor4f(0.80f, 0.85f, 0.94f, 0.94f);
            if (cy + mono_lh <= panel_bottom) {
                ui_draw_text(mono_font, inner_x, cy, info1);
            }
            cy += mono_lh + info_gap;
            if (cy + mono_lh <= panel_bottom) {
                ui_draw_text(mono_font, inner_x, cy, info2);
            }
            cy += mono_lh + info_gap;
            if (cy + mono_lh <= panel_bottom) {
                ui_draw_text(mono_font, inner_x, cy, info3);
            }

            glDisable(GL_SCISSOR_TEST);
        }

        // === 3. COMPACT BOTTOM-LEFT CONTROLS STRIP (viewport-aware, never collides with Options panel) ===
        float vp_w = st->show_options ? ((float)w - pw) : (float)w;
        if (st->show_controls && vp_w > 120.0f) {
            const char* ctrl_full  = "L-Drag: Orbit  |  R-Drag: Pan  |  Scroll: Zoom  |  WASD/QE: Fly  |  H: Toggle UI";
            const char* ctrl_med   = "L-Drag: Orbit | R-Drag: Pan | Scroll: Zoom | WASD/QE | H: UI";
            const char* ctrl_short = "Orbit/Pan/Zoom | WASD/QE | H: UI";

            float max_bar_w = vp_w - 24.0f;
            float max_txt_w = max_bar_w - 22.0f;
            const char* chosen = ctrl_full;
            if (font_measure_text(mono_font, chosen) > max_txt_w) {
                chosen = ctrl_med;
            }
            if (font_measure_text(mono_font, chosen) > max_txt_w) {
                chosen = ctrl_short;
            }

            char ctrl_buf[128];
            font_truncate_ellipsis(mono_font, chosen, max_txt_w, ctrl_buf, sizeof(ctrl_buf));
            float ctrl_txt_w = font_measure_text(mono_font, ctrl_buf);
            const float cw = ctrl_txt_w + 22.0f;
            const float ch = 26.0f;
            const float cx = 12.0f;
            const float cy = (float)h - ch - 12.0f;
            ui_fill_rect(cx, cy, cw, ch, 0.055f, 0.063f, 0.094f, 0.84f);
            ui_stroke_rect(cx, cy, cw, ch, 0.32f, 0.38f, 0.50f, 0.45f);
            glColor4f(0.80f, 0.86f, 0.95f, 0.94f);
            ui_draw_text(mono_font, cx + 11.0f, cy + (ch - mono_font->line_height) * 0.5f, ctrl_buf);
        }
    }

    // === 4. STATUS TOAST (centered in visible 3D viewport, never collides with Options panel) ===
    if (toast_text && toast_text[0] != '\0' && st->toast_alpha > 0.01f) {
        float a = st->toast_alpha;
        if (a > 1.0f) a = 1.0f;
        float vp_w = (st->show_ui && st->show_options) ? ((float)w - 260.0f) : (float)w;
        float max_toast_w = vp_w - 28.0f;
        if (max_toast_w < 120.0f) max_toast_w = 120.0f;

        char toast_buf[160];
        font_truncate_ellipsis(ui_font, toast_text, max_toast_w - 28.0f, toast_buf, sizeof(toast_buf));
        float toast_txt_w = font_measure_text(ui_font, toast_buf);
        float tw = toast_txt_w + 28.0f;
        if (tw < 120.0f) tw = 120.0f;
        if (tw > max_toast_w) tw = max_toast_w;

        float th = 30.0f;
        float tx = (vp_w - tw) * 0.5f;
        if (tx < 12.0f) tx = 12.0f;
        float ty = (float)h - th - 48.0f;

        int is_err = (strncmp(toast_text, "Error", 5) == 0 || strncmp(toast_text, "Failed", 6) == 0);
        ui_fill_rect(tx, ty, tw, th, 0.06f, 0.07f, 0.11f, 0.92f * a);
        if (is_err) {
            ui_stroke_rect(tx, ty, tw, th, 0.92f, 0.32f, 0.30f, 0.95f * a);
            glColor4f(1.0f, 0.72f, 0.70f, a);
        } else {
            ui_stroke_rect(tx, ty, tw, th, 0.92f, 0.72f, 0.34f, 0.90f * a);
            glColor4f(0.96f, 0.94f, 0.86f, a);
        }
        ui_draw_text(ui_font, tx + (tw - toast_txt_w) * 0.5f, ty + (th - ui_font->line_height) * 0.5f, toast_buf);
    }

    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);

    glPopAttrib();
}

void win_gl_end_frame(void) {
    if (g_hdc) {
        SwapBuffers(g_hdc);
    }
}

int32_t win_gl_take_dropped_path(char* out, int32_t cap) {
    if (!g_has_dropped_path || !out || cap <= 1) {
        return 0;
    }
    size_t len = strlen(g_dropped_path);
    if ((int32_t)len >= cap) {
        len = (size_t)(cap - 1);
    }
    memcpy(out, g_dropped_path, len);
    out[len] = '\0';
    g_has_dropped_path = 0;
    g_dropped_path[0] = '\0';
    return (int32_t)len;
}

int32_t win_gl_open_file_dialog(char* out, int32_t cap) {
    if (!out || cap <= 1) {
        return 0;
    }
    char path_buf[1024];
    memset(path_buf, 0, sizeof(path_buf));

    OPENFILENAMEA ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter =
        "3D Maps (*.obj;*.json)\0*.obj;*.json\0"
        "Wavefront OBJ (*.obj)\0*.obj\0"
        "Atlas JSON (*.json)\0*.json\0"
        "All Files (*.*)\0*.*\0";
    ofn.lpstrFile = path_buf;
    ofn.nMaxFile = (DWORD)sizeof(path_buf);
    ofn.lpstrTitle = "Open 3D Model (.obj) or Atlas (.json)";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

    if (!GetOpenFileNameA(&ofn)) {
        return 0;
    }

    size_t len = strlen(path_buf);
    if ((int32_t)len >= cap) {
        len = (size_t)(cap - 1);
    }
    memcpy(out, path_buf, len);
    out[len] = '\0';
    return (int32_t)len;
}

int32_t win_gl_open_folder_dialog(char* out, int32_t cap) {
    if (!out || cap <= 1) {
        return 0;
    }
    BROWSEINFOA bi;
    memset(&bi, 0, sizeof(bi));
    bi.hwndOwner = g_hwnd;
    bi.lpszTitle = "Select a Folder Containing .obj Files or atlas.json";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;

    LPITEMIDLIST pidl = SHBrowseForFolderA(&bi);
    if (!pidl) {
        return 0;
    }

    char path_buf[MAX_PATH];
    memset(path_buf, 0, sizeof(path_buf));
    BOOL ok = SHGetPathFromIDListA(pidl, path_buf);
    CoTaskMemFree((void*)pidl);
    if (!ok) {
        return 0;
    }

    size_t len = strlen(path_buf);
    if ((int32_t)len >= cap) {
        len = (size_t)(cap - 1);
    }
    memcpy(out, path_buf, len);
    out[len] = '\0';
    return (int32_t)len;
}

int32_t win_gl_save_screenshot_bmp(const char* path) {
    if (!path || path[0] == '\0' || !g_hdc || g_width <= 0 || g_height <= 0) {
        return 0;
    }

    int32_t w = g_width;
    int32_t h = g_height;
    size_t rgb_size = (size_t)w * (size_t)h * 3u;
    uint8_t* rgb = (uint8_t*)malloc(rgb_size);
    if (!rgb) {
        return 0;
    }

    glFinish();
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, rgb);

    uint32_t row_bytes = (uint32_t)w * 3u;
    uint32_t row_stride = (row_bytes + 3u) & ~3u;
    uint32_t pixel_data_size = row_stride * (uint32_t)h;
    uint32_t file_size = 54u + pixel_data_size;

    uint8_t header[54];
    memset(header, 0, sizeof(header));
    header[0] = 'B';
    header[1] = 'M';
    header[2] = (uint8_t)(file_size & 0xFFu);
    header[3] = (uint8_t)((file_size >> 8) & 0xFFu);
    header[4] = (uint8_t)((file_size >> 16) & 0xFFu);
    header[5] = (uint8_t)((file_size >> 24) & 0xFFu);
    header[10] = 54u;
    header[14] = 40u;
    header[18] = (uint8_t)((uint32_t)w & 0xFFu);
    header[19] = (uint8_t)(((uint32_t)w >> 8) & 0xFFu);
    header[20] = (uint8_t)(((uint32_t)w >> 16) & 0xFFu);
    header[21] = (uint8_t)(((uint32_t)w >> 24) & 0xFFu);
    header[22] = (uint8_t)((uint32_t)h & 0xFFu);
    header[23] = (uint8_t)(((uint32_t)h >> 8) & 0xFFu);
    header[24] = (uint8_t)(((uint32_t)h >> 16) & 0xFFu);
    header[25] = (uint8_t)(((uint32_t)h >> 24) & 0xFFu);
    header[26] = 1u;
    header[28] = 24u;
    header[34] = (uint8_t)(pixel_data_size & 0xFFu);
    header[35] = (uint8_t)((pixel_data_size >> 8) & 0xFFu);
    header[36] = (uint8_t)((pixel_data_size >> 16) & 0xFFu);
    header[37] = (uint8_t)((pixel_data_size >> 24) & 0xFFu);

    uint8_t* row_buf = (uint8_t*)calloc(1, row_stride);
    if (!row_buf) {
        free(rgb);
        return 0;
    }

    FILE* fp = fopen(path, "wb");
    if (!fp) {
        free(row_buf);
        free(rgb);
        return 0;
    }

    int32_t ok = 1;
    if (fwrite(header, 1, sizeof(header), fp) != sizeof(header)) {
        ok = 0;
    }
    for (int32_t y = 0; ok && y < h; ++y) {
        const uint8_t* src = rgb + (size_t)y * (size_t)row_bytes;
        for (int32_t x = 0; x < w; ++x) {
            row_buf[x * 3 + 0] = src[x * 3 + 2];
            row_buf[x * 3 + 1] = src[x * 3 + 1];
            row_buf[x * 3 + 2] = src[x * 3 + 0];
        }
        if (fwrite(row_buf, 1, row_stride, fp) != row_stride) {
            ok = 0;
        }
    }

    fclose(fp);
    free(row_buf);
    free(rgb);
    return ok;
}
