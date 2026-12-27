#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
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
    int32_t width;
    int32_t height;
} WinGlInput;

static HWND g_hwnd = NULL;
static HDC g_hdc = NULL;
static HGLRC g_hglrc = NULL;
static int32_t g_running = 0;
static int32_t g_width = 1280;
static int32_t g_height = 720;

static int g_left_down = 0;
static int g_right_down = 0;
static int g_last_mx = 0;
static int g_last_my = 0;

static float g_drag_dx = 0.0f;
static float g_drag_dy = 0.0f;
static float g_pan_dx = 0.0f;
static float g_pan_dy = 0.0f;
static float g_wheel = 0.0f;
static int32_t g_floor_cmd = -1;
static int32_t g_toggle_markers = 0;
static int32_t g_toggle_hud = 0;
static int32_t g_reset_cam = 0;

static GLuint g_font_title_base = 0;
static GLuint g_font_body_base = 0;

static LARGE_INTEGER g_qpc_freq;
static LARGE_INTEGER g_qpc_prev;
static int g_qpc_ready = 0;

static int g_class_registered = 0;
static const char* const kWindowClassName = "Blood3DAtlasWinGL";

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
                }
            }
            return 0;
        }
        case WM_LBUTTONDOWN:
            g_left_down = 1;
            g_last_mx = (int)(int16_t)LOWORD(lp);
            g_last_my = (int)(int16_t)HIWORD(lp);
            SetCapture(hwnd);
            return 0;
        case WM_LBUTTONUP:
            g_left_down = 0;
            if (!g_right_down) ReleaseCapture();
            return 0;
        case WM_RBUTTONDOWN:
            g_right_down = 1;
            g_last_mx = (int)(int16_t)LOWORD(lp);
            g_last_my = (int)(int16_t)HIWORD(lp);
            SetCapture(hwnd);
            return 0;
        case WM_RBUTTONUP:
            g_right_down = 0;
            if (!g_left_down) ReleaseCapture();
            return 0;
        case WM_MOUSEMOVE: {
            int mx = (int)(int16_t)LOWORD(lp);
            int my = (int)(int16_t)HIWORD(lp);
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

static void win_gl_init_fonts(void) {
    if (!g_hdc) return;

    HFONT title_font = CreateFontA(
        -15, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        ANSI_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, "Consolas"
    );
    if (title_font) {
        HFONT old_font = (HFONT)SelectObject(g_hdc, title_font);
        g_font_title_base = glGenLists(96);
        if (g_font_title_base != 0) {
            if (!wglUseFontBitmapsA(g_hdc, 32, 96, g_font_title_base)) {
                glDeleteLists(g_font_title_base, 96);
                g_font_title_base = 0;
            }
        }
        SelectObject(g_hdc, old_font);
        DeleteObject(title_font);
    }

    HFONT body_font = CreateFontA(
        -13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        ANSI_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, "Consolas"
    );
    if (body_font) {
        HFONT old_font = (HFONT)SelectObject(g_hdc, body_font);
        g_font_body_base = glGenLists(96);
        if (g_font_body_base != 0) {
            if (!wglUseFontBitmapsA(g_hdc, 32, 96, g_font_body_base)) {
                glDeleteLists(g_font_body_base, 96);
                g_font_body_base = 0;
            }
        }
        SelectObject(g_hdc, old_font);
        DeleteObject(body_font);
    }
}

void win_gl_close(void) {
    if (g_hglrc) {
        if (g_font_title_base != 0) {
            glDeleteLists(g_font_title_base, 96);
            g_font_title_base = 0;
        }
        if (g_font_body_base != 0) {
            glDeleteLists(g_font_body_base, 96);
            g_font_body_base = 0;
        }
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
    g_running = 0;
    g_left_down = 0;
    g_right_down = 0;
}

int32_t win_gl_open(int32_t width, int32_t height, const char* title) {
    if (g_hwnd) {
        win_gl_close();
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
        return 0;
    }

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

    return g_running;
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
    // Right = normalize(cross(f, up))
    float rx = fy * uz - fz * uy;
    float ry = fz * ux - fx * uz;
    float rz = fx * uy - fy * ux;
    float rlen = sqrtf(rx * rx + ry * ry + rz * rz);
    if (rlen < 1e-6f) {
        // Looking straight up or down; pick Z as fallback up
        ux = 0.0f; uy = 0.0f; uz = 1.0f;
        rx = fy * uz - fz * uy;
        ry = fz * ux - fx * uz;
        rz = fx * uy - fy * ux;
        rlen = sqrtf(rx * rx + ry * ry + rz * rz);
    }
    rx /= rlen; ry /= rlen; rz /= rlen;

    // True up = cross(r, f)
    float tux = ry * fz - rz * fy;
    float tuy = rz * fx - rx * fz;
    float tuz = rx * fy - ry * fx;

    // OpenGL column-major lookAt matrix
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

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    float aspect = (float)w / (float)h;
    win_gl_set_perspective(50.0f, aspect, 0.1f, 300.0f);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    win_gl_set_lookat(ex, ey, ez, tx, ty, tz);

    // Directional lights in world space
    GLfloat l0_pos[4] = {0.55f, 0.85f, 0.45f, 0.0f};
    GLfloat l1_pos[4] = {-0.65f, 0.40f, -0.55f, 0.0f};
    glLightfv(GL_LIGHT0, GL_POSITION, l0_pos);
    glLightfv(GL_LIGHT1, GL_POSITION, l1_pos);

    win_gl_draw_grid();
}

void win_gl_draw_triangles(const float* verts, int32_t vertex_count) {
    if (!verts || vertex_count <= 0) {
        return;
    }
    const GLsizei stride = (GLsizei)(9 * sizeof(float));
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

    // Vertical glowing beacon beam
    glDepthMask(GL_FALSE);
    glLineWidth(2.5f);
    glBegin(GL_LINES);
    glColor4f(r, g, b, 0.85f);
    glVertex3f(x, y - size * 0.8f, z);
    glColor4f(r, g, b, 0.05f);
    glVertex3f(x, y + size * 4.5f, z);
    glEnd();

    // Base halo ring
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

    // Spinning 3D octahedron diamond
    glPushMatrix();
    glTranslatef(x, y + bob, z);
    glRotatef(angle_deg, 0.0f, 1.0f, 0.0f);

    float h = scale * 1.15f;
    float w = scale * 0.65f;

    float top[3]   = {0.0f,  h, 0.0f};
    float bot[3]   = {0.0f, -h, 0.0f};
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

        // Upper pyramid facet
        glColor4f(r * shade_top, g * shade_top, b * shade_top, 0.96f);
        glVertex3fv(top);
        glVertex3fv(ring[i]);
        glVertex3fv(ring[next]);

        // Lower pyramid facet
        glColor4f(r * shade_bot, g * shade_bot, b * shade_bot, 0.96f);
        glVertex3fv(bot);
        glVertex3fv(ring[next]);
        glVertex3fv(ring[i]);
    }
    glEnd();

    // Bright wireframe highlight edges on diamond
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

static void win_gl_draw_text(GLuint font_base, float x, float y, const char* text) {
    if (font_base == 0 || !text) return;
    size_t len = strlen(text);
    if (len == 0) return;
    glRasterPos2f(x, y);
    glListBase(font_base - 32u);
    glCallLists((GLsizei)len, GL_UNSIGNED_BYTE, text);
}

void win_gl_draw_hud(
    int32_t w,
    int32_t h,
    int32_t floor_filter,
    int32_t markers_on,
    int32_t show_hud
) {
    if (w <= 0) w = g_width > 0 ? g_width : 1280;
    if (h <= 0) h = g_height > 0 ? g_height : 720;

    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_LINE_BIT | GL_LIST_BIT);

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

    if (show_hud != 0) {
        const float px = 14.0f;
        const float py = 14.0f;
        const float pw = 510.0f;
        const float ph = 112.0f;

        // Translucent dark slate panel
        glColor4f(0.05f, 0.06f, 0.10f, 0.78f);
        glBegin(GL_QUADS);
        glVertex2f(px,      py);
        glVertex2f(px + pw, py);
        glVertex2f(px + pw, py + ph);
        glVertex2f(px,      py + ph);
        glEnd();

        // Warm gold top accent bar
        glColor4f(0.92f, 0.72f, 0.34f, 0.92f);
        glBegin(GL_QUADS);
        glVertex2f(px,      py);
        glVertex2f(px + pw, py);
        glVertex2f(px + pw, py + 2.5f);
        glVertex2f(px,      py + 2.5f);
        glEnd();

        // Subtle outer border
        glLineWidth(1.0f);
        glColor4f(0.45f, 0.54f, 0.70f, 0.45f);
        glBegin(GL_LINE_LOOP);
        glVertex2f(px + 0.5f,      py + 0.5f);
        glVertex2f(px + pw - 0.5f, py + 0.5f);
        glVertex2f(px + pw - 0.5f, py + ph - 0.5f);
        glVertex2f(px + 0.5f,      py + ph - 0.5f);
        glEnd();

        // Divider below header
        glColor4f(0.45f, 0.54f, 0.70f, 0.30f);
        glBegin(GL_LINES);
        glVertex2f(px + 12.0f,      py + 36.0f);
        glVertex2f(px + pw - 12.0f, py + 36.0f);
        glEnd();

        // Header + live status
        const char* floor_str = "All";
        if (floor_filter == 1) floor_str = "1";
        else if (floor_filter == 2) floor_str = "2";
        const char* marker_str = markers_on ? "ON" : "OFF";

        char header_buf[128];
        snprintf(
            header_buf,
            sizeof(header_buf),
            "BLOOD 3D ATLAS  |  Floor: %s  |  Markers: %s",
            floor_str,
            marker_str
        );

        GLuint title_font = g_font_title_base ? g_font_title_base : g_font_body_base;
        GLuint body_font = g_font_body_base ? g_font_body_base : g_font_title_base;

        glColor4f(0.98f, 0.86f, 0.58f, 1.0f);
        win_gl_draw_text(title_font, px + 14.0f, py + 25.0f, header_buf);

        glColor4f(0.86f, 0.90f, 0.96f, 0.96f);
        win_gl_draw_text(body_font, px + 14.0f, py + 56.0f, "L-Drag: Orbit   R-Drag: Pan   Scroll: Zoom");
        win_gl_draw_text(body_font, px + 14.0f, py + 76.0f, "WASD / QE: Fly   Shift: Fast");
        glColor4f(0.72f, 0.80f, 0.92f, 0.95f);
        win_gl_draw_text(body_font, px + 14.0f, py + 96.0f, "1/2/0: Floor   M: Markers   H: Toggle HUD   R: Reset   Esc: Quit");
    } else {
        const float px = 14.0f;
        const float py = 14.0f;
        const float pw = 112.0f;
        const float ph = 26.0f;

        glColor4f(0.05f, 0.06f, 0.10f, 0.65f);
        glBegin(GL_QUADS);
        glVertex2f(px,      py);
        glVertex2f(px + pw, py);
        glVertex2f(px + pw, py + ph);
        glVertex2f(px,      py + ph);
        glEnd();

        glLineWidth(1.0f);
        glColor4f(0.45f, 0.54f, 0.70f, 0.40f);
        glBegin(GL_LINE_LOOP);
        glVertex2f(px + 0.5f,      py + 0.5f);
        glVertex2f(px + pw - 0.5f, py + 0.5f);
        glVertex2f(px + pw - 0.5f, py + ph - 0.5f);
        glVertex2f(px + 0.5f,      py + ph - 0.5f);
        glEnd();

        GLuint body_font = g_font_body_base ? g_font_body_base : g_font_title_base;
        glColor4f(0.80f, 0.86f, 0.94f, 0.90f);
        win_gl_draw_text(body_font, px + 12.0f, py + 17.0f, "H: Show HUD");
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
    header[14] = 40u; // BITMAPINFOHEADER size
    header[18] = (uint8_t)((uint32_t)w & 0xFFu);
    header[19] = (uint8_t)(((uint32_t)w >> 8) & 0xFFu);
    header[20] = (uint8_t)(((uint32_t)w >> 16) & 0xFFu);
    header[21] = (uint8_t)(((uint32_t)w >> 24) & 0xFFu);
    header[22] = (uint8_t)((uint32_t)h & 0xFFu);
    header[23] = (uint8_t)(((uint32_t)h >> 8) & 0xFFu);
    header[24] = (uint8_t)(((uint32_t)h >> 16) & 0xFFu);
    header[25] = (uint8_t)(((uint32_t)h >> 24) & 0xFFu);
    header[26] = 1u;  // planes
    header[28] = 24u; // bits per pixel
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
            row_buf[x * 3 + 0] = src[x * 3 + 2]; // B
            row_buf[x * 3 + 1] = src[x * 3 + 1]; // G
            row_buf[x * 3 + 2] = src[x * 3 + 0]; // R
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
