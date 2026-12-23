/*
 * The logic of the ReactOS calculator (winmain.c) without a window: commands in,
 * texts and button states out. Depends on neither Win32 nor Qt.
 */
#ifndef CALC_CORE_H
#define CALC_CORE_H
#include "resource.h"
#ifdef __cplusplus
extern "C" {
#endif

enum { LAYOUT_SCIENTIFIC = 0, LAYOUT_STANDARD = 1, LAYOUT_CONVERSION = 2 };

void core_reset(void);                       /* full reset, as after startup */
void core_set_layout(int layout);            /* switch the mode, as the original does */
int  core_layout(void);
void core_set_locale(const char *decimal, const char *thousand); /* UTF-8 */
void core_set_error_text(const char *text);

/* Press the IDC_* button. Returns 0 if it is not available now. */
int  core_press(int idc);
int  core_enabled(int idc);
int  core_visible(int idc);
int  core_checked(int idc);                  /* radio buttons, Inv, Hyp */
int  core_color(int idc);                    /* 0xRRGGBB or -1 */

const char *core_display(void);
const char *core_paren(void);
const char *core_memory(void);
void core_copy_text(char *dst, int size);
void core_paste(const char *text);
int  core_grouping(void);
void core_set_grouping(int on);

/* Keyboard: ch is an upper-case character, vk is a VK_* code, ctrl is a letter pressed with Ctrl.
 * exists() tells whether the current mode has the button. Returns IDC_* or 0. */
int  core_key(int ch, int vk, int ctrl, int (*exists)(int idc, void *ctx), void *ctx);

/* Statistics */
void core_stat_open(int open);
int  core_stat_is_open(void);
int  calc_stat_count(void);
void core_stat_text(int n, char *dst, int size);
void core_stat_load(int n);
void core_stat_delete(int n);
void core_stat_clear(void);

/* Unit conversion: indices into conv_table */
void core_convert(int category, int from, int to);

#ifdef __cplusplus
}
#endif
#endif
