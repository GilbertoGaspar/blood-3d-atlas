#include "win_gl_internal.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

void win_gl_init_fonts(void) {
    win_gl_bake_font(&g_win.font_title, 17, FW_BOLD,   "Bahnschrift",   "Segoe UI");
    win_gl_bake_font(&g_win.font_ui,    14, FW_NORMAL, "Bahnschrift",   "Segoe UI");
    win_gl_bake_font(&g_win.font_mono,  13, FW_NORMAL, "Cascadia Mono", "Consolas");
}

void win_gl_free_fonts(void) {
    win_gl_free_font(&g_win.font_title);
    win_gl_free_font(&g_win.font_ui);
    win_gl_free_font(&g_win.font_mono);
}

float font_measure_text(const GlFontAtlas* font, const char* text) {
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

void font_truncate_ellipsis(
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

void ui_draw_text(const GlFontAtlas* font, float x, float y, const char* text) {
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
