/*
** MPC823 Video Controller
** =======================
** (C) 2000 by Paolo Scaffardi (arsenio@tin.it)
** AIRVENT SAM s.p.a - RIMINI(ITALY)
**
*/

#ifndef _VIDEO_H_
#define _VIDEO_H_

/* Video functions */
int drv_video_init(void);

int	video_init	(void *videobase);
void	video_putc	(const char c);
void	video_puts	(const char *s);
void	video_printf	(const char *fmt, ...);

//copy from mtk u-boot-1.1.6 /include/video.h
void video_clean_screen(void);
void video_set_cursor(int row, int col);
int  video_get_rows(void);
int  video_get_colums(void);

/* Absolute-pixel primitives used by the NovaLK boot menu. */
void video_fill_rect(unsigned int color, int x, int y, int w, int h);
void video_draw_text(int x, int y, int scale, unsigned int fg,
                     unsigned int bg, const char *s);
int  video_text_width(int scale, const char *s);
int  video_screen_width(void);
int  video_screen_height(void);
void video_refresh(void);
void video_clear_canvas(unsigned int color);

#endif
