#include "win_gl_internal.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void win_gl_setup_gl_state(void) {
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

void win_gl_set_render_opts(int32_t show_grid, int32_t wireframe) {
    g_win.show_grid = show_grid ? 1 : 0;
    g_win.wireframe = wireframe ? 1 : 0;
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
    if (w <= 0) w = g_win.width > 0 ? g_win.width : 1280;
    if (h <= 0) h = g_win.height > 0 ? g_win.height : 720;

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

    if (g_win.show_grid) {
        win_gl_draw_grid();
    }
}

void win_gl_draw_triangles(const float* verts, int32_t vertex_count) {
    if (!verts || vertex_count <= 0) {
        return;
    }
    const GLsizei stride = (GLsizei)(9 * sizeof(float));
    glPolygonMode(GL_FRONT_AND_BACK, g_win.wireframe ? GL_LINE : GL_FILL);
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

void win_gl_end_frame(void) {
    if (g_win.hdc) {
        SwapBuffers(g_win.hdc);
    }
}

int32_t win_gl_save_screenshot_bmp(const char* path) {
    if (!path || path[0] == '\0' || !g_win.hdc || g_win.width <= 0 || g_win.height <= 0) {
        return 0;
    }

    int32_t w = g_win.width;
    int32_t h = g_win.height;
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
