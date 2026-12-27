#include "win_gl_internal.h"
#include <stdio.h>
#include <string.h>

int win_gl_pt_in_rect(float mx, float my, float x, float y, float w, float h) {
    return (mx >= x && mx <= x + w && my >= y && my <= y + h) ? 1 : 0;
}

int win_gl_point_in_ui(float mx, float my) {
    if (!g_win.ui_visible) {
        return win_gl_pt_in_rect(mx, my, 12.0f, 10.0f, 118.0f, 26.0f);
    }
    if (my <= 38.0f) {
        return 1;
    }
    if (g_win.options_visible) {
        if (win_gl_pt_in_rect(mx, my, g_win.panel_x, g_win.panel_y, g_win.panel_w, g_win.panel_h)) {
            return 1;
        }
    }
    return 0;
}

int32_t win_gl_hit_test_ui(float mx, float my) {
    for (int32_t i = 0; i < g_win.ui_rect_count; ++i) {
        const UiRect* r = &g_win.ui_rects[i];
        if (win_gl_pt_in_rect(mx, my, r->x, r->y, r->w, r->h)) {
            return r->action;
        }
    }
    return UI_ACTION_NONE;
}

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

static void ui_register_rect(float x, float y, float w, float h, int32_t action) {
    if (g_win.ui_rect_count < MAX_UI_RECTS) {
        UiRect* r = &g_win.ui_rects[g_win.ui_rect_count++];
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
    int hovered = win_gl_pt_in_rect((float)g_win.mouse_x, (float)g_win.mouse_y, x, y, w, h);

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

    const GlFontAtlas* font = &g_win.font_ui;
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
    int hovered = win_gl_pt_in_rect((float)g_win.mouse_x, (float)g_win.mouse_y, x, y, w, h);

    if (hovered) {
        ui_fill_rect(x, y, w, h, 0.18f, 0.21f, 0.30f, 0.80f);
    } else {
        ui_fill_rect(x, y, w, h, 0.09f, 0.11f, 0.16f, 0.55f);
    }

    const GlFontAtlas* ui_f = &g_win.font_ui;
    const GlFontAtlas* mono_f = &g_win.font_mono;

    glColor4f(0.86f, 0.90f, 0.96f, 0.96f);
    ui_draw_text(ui_f, x + 8.0f, y + (h - ui_f->line_height) * 0.5f, label);

    float pill_w = 38.0f;
    float pill_h = h < 19.0f ? (h - 2.0f) : 18.0f;
    if (pill_h < 13.0f) pill_h = 13.0f;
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

    int32_t w = st->width > 0 ? st->width : (g_win.width > 0 ? g_win.width : 1280);
    int32_t h = st->height > 0 ? st->height : (g_win.height > 0 ? g_win.height : 720);

    g_win.ui_visible = st->show_ui ? 1 : 0;
    g_win.options_visible = st->show_options ? 1 : 0;
    g_win.ui_rect_count = 0;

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

    const GlFontAtlas* title_font = &g_win.font_title;
    const GlFontAtlas* ui_font    = &g_win.font_ui;
    const GlFontAtlas* mono_font  = &g_win.font_mono;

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
            const float pad_top = ultra_compact ? 4.0f : (compact ? 6.0f : 10.0f);
            const float pad_bot = ultra_compact ? 5.0f : (compact ? 7.0f : 11.0f);
            const float btn_h = ultra_compact ? 18.0f : (compact ? 20.0f : 26.0f);
            const float btn_gap = ultra_compact ? 2.0f : (compact ? 3.0f : 5.0f);
            const float row_h = ultra_compact ? 17.0f : (compact ? 19.0f : 24.0f);
            const float row_gap = ultra_compact ? 1.0f : 2.0f;
            const float hdr_line_gap = ultra_compact ? 1.0f : (compact ? 2.0f : 3.0f);
            const float hdr_after_gap = ultra_compact ? 3.0f : (compact ? 4.0f : 7.0f);
            const float sec_gap = ultra_compact ? 3.0f : (compact ? 5.0f : 11.0f);
            const float info_gap = ultra_compact ? 1.0f : (compact ? 2.0f : 3.0f);
            const float ui_lh = ui_font->line_height > 1.0f ? ui_font->line_height : 14.0f;
            const float mono_lh = mono_font->line_height > 1.0f ? mono_font->line_height : 13.0f;
            const float hdr_h = ui_lh + hdr_line_gap + hdr_after_gap;

            float ph = pad_top;
            ph += hdr_h + 3.0f * btn_h + 2.0f * btn_gap + (show_tip ? ((compact ? 2.0f : 4.0f) + mono_lh) : 0.0f) + sec_gap;
            ph += hdr_h + btn_h + sec_gap;
            ph += hdr_h + 6.0f * row_h + 5.0f * row_gap + sec_gap;
            ph += hdr_h + 2.0f * btn_h + btn_gap + sec_gap;
            ph += hdr_h + 3.0f * mono_lh + 2.0f * info_gap + pad_bot;
            if (py + ph > (float)h) {
                ph = (float)h - py;
            }
            if (ph < 16.0f) ph = 16.0f;

            g_win.panel_x = px;
            g_win.panel_y = py;
            g_win.panel_w = pw;
            g_win.panel_h = ph;

            ui_fill_rect(px, py, pw, ph, 0.055f, 0.063f, 0.094f, 0.88f);
            ui_stroke_rect(px, py, pw, ph, 0.30f, 0.36f, 0.48f, 0.50f);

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
            cy += row_h + row_gap;
            if (cy + row_h <= panel_bottom) {
                ui_draw_toggle_row(inner_x, cy, inner_w, row_h, "VSync", UI_ACTION_TOGGLE_VSYNC, st->vsync_on != 0);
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

        // === 3. COMPACT BOTTOM-LEFT CONTROLS STRIP ===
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

    // === 4. STATUS TOAST (centered in visible 3D viewport) ===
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
