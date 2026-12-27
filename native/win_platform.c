#include "win_gl_internal.h"
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <objbase.h>
#include <string.h>

WinGlState g_win = {
    .width = 1280,
    .height = 720,
    .mouse_x = -1000,
    .mouse_y = -1000,
    .floor_cmd = -1,
    .show_grid = 1,
    .ui_visible = 1,
    .options_visible = 1,
    .panel_y = 38.0f,
    .panel_w = 260.0f,
    .panel_h = 524.0f
};

static const char* const kWindowClassName = "Blood3DAtlasWinGL";

static LRESULT CALLBACK win_gl_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CLOSE:
            g_win.running = 0;
            return 0;
        case WM_DESTROY:
            g_win.running = 0;
            return 0;
        case WM_SIZE: {
            int32_t nw = (int32_t)LOWORD(lp);
            int32_t nh = (int32_t)HIWORD(lp);
            if (nw > 0) g_win.width = nw;
            if (nh > 0) g_win.height = nh;
            return 0;
        }
        case WM_DROPFILES: {
            HDROP hdrop = (HDROP)wp;
            UINT copied = DragQueryFileA(hdrop, 0, g_win.dropped_path, (UINT)sizeof(g_win.dropped_path));
            if (copied > 0) {
                g_win.dropped_path[sizeof(g_win.dropped_path) - 1] = '\0';
                g_win.has_dropped_path = 1;
            }
            DragFinish(hdrop);
            return 0;
        }
        case WM_KEYDOWN: {
            int is_repeat = ((lp & (1L << 30)) != 0);
            if (wp == VK_ESCAPE) {
                g_win.running = 0;
            } else if (!is_repeat) {
                if (wp == '0' || wp == VK_NUMPAD0) {
                    g_win.floor_cmd = 0;
                } else if (wp == '1' || wp == VK_NUMPAD1) {
                    g_win.floor_cmd = 1;
                } else if (wp == '2' || wp == VK_NUMPAD2) {
                    g_win.floor_cmd = 2;
                } else if (wp == 'M') {
                    g_win.toggle_markers = 1;
                } else if (wp == 'H') {
                    g_win.toggle_hud = 1;
                } else if (wp == 'R') {
                    g_win.reset_cam = 1;
                } else if (wp == 'O') {
                    g_win.ui_action = UI_ACTION_TOGGLE_OPTIONS;
                } else if (wp == 'G') {
                    g_win.ui_action = UI_ACTION_TOGGLE_GRID;
                } else if (wp == 'F') {
                    g_win.ui_action = UI_ACTION_TOGGLE_WIREFRAME;
                }
            }
            return 0;
        }
        case WM_LBUTTONDOWN: {
            int mx = (int)(int16_t)LOWORD(lp);
            int my = (int)(int16_t)HIWORD(lp);
            g_win.mouse_x = mx;
            g_win.mouse_y = my;
            if (win_gl_point_in_ui((float)mx, (float)my)) {
                int32_t act = win_gl_hit_test_ui((float)mx, (float)my);
                if (act != UI_ACTION_NONE) {
                    g_win.ui_action = act;
                }
                return 0;
            }
            g_win.left_down = 1;
            g_win.last_mx = mx;
            g_win.last_my = my;
            SetCapture(hwnd);
            return 0;
        }
        case WM_LBUTTONUP:
            g_win.left_down = 0;
            if (!g_win.right_down) ReleaseCapture();
            return 0;
        case WM_CAPTURECHANGED:
        case WM_KILLFOCUS:
            g_win.left_down = 0;
            g_win.right_down = 0;
            return 0;
        case WM_RBUTTONDOWN: {
            int mx = (int)(int16_t)LOWORD(lp);
            int my = (int)(int16_t)HIWORD(lp);
            g_win.mouse_x = mx;
            g_win.mouse_y = my;
            if (win_gl_point_in_ui((float)mx, (float)my)) {
                return 0;
            }
            g_win.right_down = 1;
            g_win.last_mx = mx;
            g_win.last_my = my;
            SetCapture(hwnd);
            return 0;
        }
        case WM_RBUTTONUP:
            g_win.right_down = 0;
            if (!g_win.left_down) ReleaseCapture();
            return 0;
        case WM_MOUSEMOVE: {
            int mx = (int)(int16_t)LOWORD(lp);
            int my = (int)(int16_t)HIWORD(lp);
            g_win.mouse_x = mx;
            g_win.mouse_y = my;
            int dx = mx - g_win.last_mx;
            int dy = my - g_win.last_my;
            g_win.last_mx = mx;
            g_win.last_my = my;
            if (g_win.left_down) {
                g_win.drag_dx += (float)dx;
                g_win.drag_dy += (float)dy;
            }
            if (g_win.right_down) {
                g_win.pan_dx += (float)dx;
                g_win.pan_dy += (float)dy;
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
            g_win.wheel += (float)delta / 120.0f;
            return 0;
        }
        default:
            return DefWindowProcA(hwnd, msg, wp, lp);
    }
}

void win_gl_close(void) {
    if (g_win.hglrc) {
        win_gl_free_fonts();
        wglMakeCurrent(NULL, NULL);
        wglDeleteContext(g_win.hglrc);
        g_win.hglrc = NULL;
    }
    g_win.swap_interval_fn = NULL;
    if (g_win.hdc && g_win.hwnd) {
        ReleaseDC(g_win.hwnd, g_win.hdc);
        g_win.hdc = NULL;
    }
    if (g_win.hwnd) {
        DestroyWindow(g_win.hwnd);
        g_win.hwnd = NULL;
    }
    if (g_win.com_init) {
        CoUninitialize();
        g_win.com_init = 0;
    }
    g_win.running = 0;
    g_win.left_down = 0;
    g_win.right_down = 0;
}

int32_t win_gl_open(int32_t width, int32_t height, const char* title) {
    if (g_win.hwnd) {
        win_gl_close();
    }

    HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (SUCCEEDED(hr)) {
        g_win.com_init = 1;
    }

    if (width < 64) width = 64;
    if (height < 64) height = 64;
    g_win.width = width;
    g_win.height = height;

    HINSTANCE hinst = GetModuleHandleA(NULL);
    if (!g_win.class_registered) {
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
        g_win.class_registered = 1;
    }

    DWORD style = WS_OVERLAPPEDWINDOW;
    RECT rc = {0, 0, width, height};
    AdjustWindowRect(&rc, style, FALSE);

    const char* win_title = (title && title[0] != '\0') ? title : "Blood 3D Atlas";
    g_win.hwnd = CreateWindowExA(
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
    if (!g_win.hwnd) {
        win_gl_close();
        return 0;
    }

    DragAcceptFiles(g_win.hwnd, TRUE);

    g_win.hdc = GetDC(g_win.hwnd);
    if (!g_win.hdc) {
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

    int pf = ChoosePixelFormat(g_win.hdc, &pfd);
    if (pf == 0 || !SetPixelFormat(g_win.hdc, pf, &pfd)) {
        win_gl_close();
        return 0;
    }

    g_win.hglrc = wglCreateContext(g_win.hdc);
    if (!g_win.hglrc || !wglMakeCurrent(g_win.hdc, g_win.hglrc)) {
        win_gl_close();
        return 0;
    }

    PROC swap_proc = wglGetProcAddress("wglSwapIntervalEXT");
    g_win.swap_interval_fn = NULL;
    if (swap_proc) {
        memcpy(&g_win.swap_interval_fn, &swap_proc, sizeof(g_win.swap_interval_fn));
    }

    ShowWindow(g_win.hwnd, SW_SHOW);
    UpdateWindow(g_win.hwnd);

    RECT client_rc;
    if (GetClientRect(g_win.hwnd, &client_rc)) {
        int32_t cw = client_rc.right - client_rc.left;
        int32_t ch = client_rc.bottom - client_rc.top;
        if (cw > 0) g_win.width = cw;
        if (ch > 0) g_win.height = ch;
    }

    win_gl_setup_gl_state();
    win_gl_init_fonts();

    QueryPerformanceFrequency(&g_win.qpc_freq);
    QueryPerformanceCounter(&g_win.qpc_prev);
    g_win.qpc_ready = 1;

    g_win.drag_dx = 0.0f;
    g_win.drag_dy = 0.0f;
    g_win.pan_dx = 0.0f;
    g_win.pan_dy = 0.0f;
    g_win.wheel = 0.0f;
    g_win.floor_cmd = -1;
    g_win.toggle_markers = 0;
    g_win.toggle_hud = 0;
    g_win.reset_cam = 0;
    g_win.ui_action = UI_ACTION_NONE;
    g_win.has_dropped_path = 0;
    g_win.dropped_path[0] = '\0';
    g_win.running = 1;

    return 1;
}

int32_t win_gl_poll(WinGlInput* out) {
    MSG msg;
    while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            g_win.running = 0;
        }
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    float dt = 1.0f / 60.0f;
    float raw_dt = 1.0f / 60.0f;
    if (g_win.qpc_ready && g_win.qpc_freq.QuadPart > 0) {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        double elapsed = (double)(now.QuadPart - g_win.qpc_prev.QuadPart) / (double)g_win.qpc_freq.QuadPart;
        g_win.qpc_prev = now;
        double raw = elapsed < 1e-7 ? 1e-7 : elapsed;
        raw_dt = (float)raw;
        if (elapsed < 0.0001) elapsed = 0.0001;
        if (elapsed > 0.1) elapsed = 0.1;
        dt = (float)elapsed;
    }

    uint32_t keys = 0;
    if (g_win.hwnd && GetForegroundWindow() == g_win.hwnd) {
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
        out->raw_dt_sec = raw_dt;
        out->drag_dx = g_win.drag_dx;
        out->drag_dy = g_win.drag_dy;
        out->pan_dx = g_win.pan_dx;
        out->pan_dy = g_win.pan_dy;
        out->wheel = g_win.wheel;
        out->key_mask = keys;
        out->floor_cmd = g_win.floor_cmd;
        out->toggle_markers = g_win.toggle_markers;
        out->toggle_hud = g_win.toggle_hud;
        out->reset_cam = g_win.reset_cam;
        out->ui_action = g_win.ui_action;
        out->width = g_win.width;
        out->height = g_win.height;
    }

    g_win.drag_dx = 0.0f;
    g_win.drag_dy = 0.0f;
    g_win.pan_dx = 0.0f;
    g_win.pan_dy = 0.0f;
    g_win.wheel = 0.0f;
    g_win.floor_cmd = -1;
    g_win.toggle_markers = 0;
    g_win.toggle_hud = 0;
    g_win.reset_cam = 0;
    g_win.ui_action = UI_ACTION_NONE;

    return g_win.running;
}

void win_gl_set_vsync(int32_t enabled) {
    if (g_win.swap_interval_fn) {
        g_win.swap_interval_fn(enabled ? 1 : 0);
    }
}

void win_gl_reset_frame_timer(void) {
    if (g_win.qpc_ready) {
        QueryPerformanceCounter(&g_win.qpc_prev);
    }
}

int32_t win_gl_take_dropped_path(char* out, int32_t cap) {
    if (!g_win.has_dropped_path || !out || cap <= 1) {
        return 0;
    }
    size_t len = strlen(g_win.dropped_path);
    if ((int32_t)len >= cap) {
        len = (size_t)(cap - 1);
    }
    memcpy(out, g_win.dropped_path, len);
    out[len] = '\0';
    g_win.has_dropped_path = 0;
    g_win.dropped_path[0] = '\0';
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
    ofn.hwndOwner = g_win.hwnd;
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
    bi.hwndOwner = g_win.hwnd;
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
