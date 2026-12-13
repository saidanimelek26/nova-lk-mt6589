/*
 * MT6589 absolute-pixel video backend for the NovaLK boot menu.
 *
 * The NovaLK UI uses a small set of primitives:
 *
 *   video_fill_rect(color, x, y, w, h)
 *   video_draw_text(x, y, scale, fg, bg, string)
 *   video_refresh()
 *   video_screen_width() / video_screen_height()
 *   video_text_width(scale, string)
 *
 * Colors are 0x00RRGGBB.  The MT6589 panel is RGB565.
 *
 * Drawing is done into the third framebuffer page (mt_get_tempfb_addr()),
 * which is otherwise used only as a temporary logo buffer.  video_refresh()
 * copies that stable canvas to the hardware page and asks the display driver
 * to latch it, so partial redraws do not disappear when the driver flips
 * between its two display buffers.
 */

#include <string.h>

#include <video.h>
#include <video_font.h>

#include <platform/mt_typedefs.h>
#include <platform/disp_drv.h>
#include <platform/mt_disp_drv.h>

static unsigned short *canvas;
static int canvas_w;
static int canvas_h;
static int canvas_pitch;

static void canvas_init(void)
{
    if (canvas != NULL)
        return;

    canvas_w = (int)DISP_GetScreenWidth();
    canvas_h = (int)DISP_GetScreenHeight();
    canvas_pitch = (canvas_w + 31) & ~31;

    canvas = (unsigned short *)mt_get_tempfb_addr();
    memset(canvas, 0, (size_t)canvas_pitch * canvas_h * 2);
}

static unsigned short rgb565(unsigned int color)
{
    unsigned int r = (color >> 16) & 0xff;
    unsigned int g = (color >> 8) & 0xff;
    unsigned int b = color & 0xff;

    return (unsigned short)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

void video_fill_rect(unsigned int color, int x, int y, int w, int h)
{
    unsigned short c;
    unsigned short *row;
    int j;

    canvas_init();

    if (x < 0) {
        w += x;
        x = 0;
    }
    if (y < 0) {
        h += y;
        y = 0;
    }
    if (x + w > canvas_w)
        w = canvas_w - x;
    if (y + h > canvas_h)
        h = canvas_h - y;
    if (w <= 0 || h <= 0)
        return;

    c = rgb565(color);
    row = canvas + (size_t)y * canvas_pitch + x;
    for (j = 0; j < h; j++) {
        int i;
        for (i = 0; i < w; i++)
            row[i] = c;
        row += canvas_pitch;
    }
}

void video_draw_text(int x, int y, int scale, unsigned int fg,
                     unsigned int bg, const char *s)
{
    canvas_init();

    if (scale < 1)
        scale = 1;

    while (*s) {
        unsigned char ch = (unsigned char)*s++;
        const unsigned char *glyph =
            video_fontdata + (size_t)ch * VIDEO_FONT_HEIGHT;
        int row, col;

        video_fill_rect(bg, x, y, VIDEO_FONT_WIDTH * scale,
                        VIDEO_FONT_HEIGHT * scale);

        for (row = 0; row < VIDEO_FONT_HEIGHT; row++) {
            unsigned char bits = glyph[row];
            for (col = 0; col < VIDEO_FONT_WIDTH; col++) {
                if (bits & (0x80 >> col))
                    video_fill_rect(fg, x + col * scale, y + row * scale,
                                    scale, scale);
            }
        }
        x += VIDEO_FONT_WIDTH * scale;
    }
}

int video_text_width(int scale, const char *s)
{
    if (scale < 1)
        scale = 1;
    return (int)strlen(s) * VIDEO_FONT_WIDTH * scale;
}

int video_screen_width(void)
{
    canvas_init();
    return canvas_w;
}

int video_screen_height(void)
{
    canvas_init();
    return canvas_h;
}

void video_refresh(void)
{
    unsigned short *dst;

    canvas_init();

    dst = (unsigned short *)mt_get_fb_addr();
    if (dst == NULL)
        return;

    memcpy(dst, canvas, (size_t)canvas_pitch * canvas_h * 2);
    mt_disp_update(0, 0, canvas_w, canvas_h);
}

void video_clear_canvas(unsigned int color)
{
    canvas_init();
    video_fill_rect(color, 0, 0, canvas_w, canvas_h);
    video_refresh();
}
