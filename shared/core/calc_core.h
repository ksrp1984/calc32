/*
 * The logic of the ReactOS calculator (winmain.c) without a window: commands in,
 * texts and button states out. Standard C and C++ only: no operating system, no window library.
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
int  core_grouping(void);
void core_set_grouping(int on);

/* Keys without a character. The window translates the codes of its own library into these. */
enum {
    CORE_KEY_BACK = 0x08, CORE_KEY_RETURN = 0x0D, CORE_KEY_ESCAPE = 0x1B,
    CORE_KEY_INSERT = 0x2D, CORE_KEY_DELETE = 0x2E,
    CORE_KEY_F2 = 0x71, CORE_KEY_F3, CORE_KEY_F4, CORE_KEY_F5, CORE_KEY_F6, CORE_KEY_F7,
    CORE_KEY_F8, CORE_KEY_F9, CORE_KEY_F10, CORE_KEY_F11, CORE_KEY_F12
};

/* Keyboard: ch is an upper-case character, key is a CORE_KEY_* code, ctrl is a letter pressed with Ctrl.
 * exists() tells whether the current mode has the button. Returns IDC_* or 0. */
int  core_key(int ch, int key, int ctrl, int (*exists)(int idc, void *ctx), void *ctx);

/* Text from the clipboard: numbers in any usual form, and what the keyboard does for the other characters */
void core_paste(const char *text, int (*exists)(int idc, void *ctx), void *ctx);

/* What has been typed of the current calculation, UTF-8: "((2 + 3) + 4) * 2", after "=": "((2 + 3) + 4) * 2 =".
 * Empty if nothing has been typed */
const char *core_expression(void);

/* The bits of the number on the display, as Bin shows them. Returns how many there are: 64 in Dec, the chosen size in Hex, Oct
 * and Bin, 0 if there is an error or the number does not fit into 64 bits. core_press(IDC_BIT_FIRST + n) flips bit n */
enum { IDC_BIT_FIRST = 3000 };
int core_bits(unsigned long long *bits);

/* Puts a constant on the display; the expression shows its symbol. value: "6.62607015e-34", NULL: pi */
void core_constant(const char *symbol, const char *value);

/* Statistics */
void core_stat_open(int open);
int  core_stat_is_open(void);
int  calc_stat_count(void);
void core_stat_text(int n, char *dst, int size);
void core_stat_load(int n);
void core_stat_delete(int n);
void core_stat_clear(void);

/* History: what was calculated with "=", the newest first; the texts are UTF-8 */
int  core_history_count(void);
const char *core_history_expression(int n);
const char *core_history_result(int n);
int  core_history_base(int n);               /* IDC_RADIO_* */
void core_history_load(int n);               /* puts the result on the display */
void core_history_clear(void);

/* 1: with the ReactOS bugs fixed; 0: exactly like ReactOS, for the tests (see docs/reactos-bugs.md) */
extern int calc_fixes;

/* Unit conversion: indices into conv_table */
void core_convert(int category, int from, int to);

#ifdef __cplusplus
}
#endif
#endif
