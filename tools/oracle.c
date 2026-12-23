/*
 * The reference: the real ReactOS Calc (unmodified winmain.c) under Wine.
 * Reads lines "layout;cmd cmd ..." and writes what the display shows after every command.
 * Commands: a number presses the IDC_* button, Ln switches the mode, G toggles digit grouping,
 *          Kc,f,t converts units, S opens the statistics window.
 */
#include <stdlib.h>
#define _tWinMain original_main
#define WinMain   original_main
#include "winmain.c"
#undef  WinMain
#include "convert.c"

static LONG WINAPI on_crash(EXCEPTION_POINTERS *e) { TerminateProcess(GetCurrentProcess(), 99); return 0; }

static void pump(void)
{
    MSG m;
    while (PeekMessage(&m, NULL, 0, 0, PM_REMOVE))
        if (m.message != WM_QUIT) { TranslateMessage(&m); DispatchMessage(&m); }
}

static void open_layout(int layout)
{
    static const int ids[] = { IDD_DIALOG_SCIENTIFIC, IDD_DIALOG_STANDARD, IDD_DIALOG_CONVERSION };
    if (calc.hWnd) { DestroyWindow(calc.hWnd); pump(); }
    calc.layout = layout;
    CreateDialog(calc.hInstance, MAKEINTRESOURCE(ids[layout]), NULL, DlgMainProc);
    ShowWindow(calc.hWnd, SW_HIDE);
    pump();
}

static void pick(int combo, DWORD unit)
{
    TCHAR txt[128];
    LoadString(calc.hInstance, unit, txt, SIZEOF(txt));
    SendDlgItemMessage(calc.hWnd, combo, CB_SETCURSEL,
        SendDlgItemMessage(calc.hWnd, combo, CB_FINDSTRINGEXACT, -1, (LPARAM)txt), 0);
}

static void show(FILE *out)
{
    TCHAR w[600]; char a[600]; int i;
    static const int f[] = { IDC_TEXT_OUTPUT, IDC_TEXT_PARENT, IDC_TEXT_MEMORY };
    for (i = 0; i < 3; i++) {
        w[0] = 0;
        GetDlgItemText(calc.hWnd, f[i], w, SIZEOF(w));
        WideCharToMultiByte(CP_UTF8, 0, w, -1, a, sizeof(a), NULL, NULL);
        fprintf(out, "%s%s", a, i < 2 ? "|" : "");
    }
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, LPWSTR cmd, int show_cmd)
{
    static char line[65536];
    FILE *in = fopen("oracle.in", "r"), *out = fopen("oracle.out", "a");
    int skip = 0, n = 0;
    FILE *s = fopen("oracle.skip", "r");
    if (s) { fscanf(s, "%d", &skip); fclose(s); }

    SetUnhandledExceptionFilter(on_crash);
    InitCommonControls();
    calc.hInstance = inst; calc.x_coord = calc.y_coord = -1;
    UpdateNumberIntl();
    start_rpn_engine();
    HtmlHelp_Start(inst); Theme_Start(inst);

    while (fgets(line, sizeof(line), in)) {
        char *t;
        if (n++ < skip) continue;
        /* reset to the "just started" state */
        flush_postfix(); clean_stat_list(); percent_mode = FALSE;
        memset(&calc.memory, 0, sizeof(calc.memory));
        memset(calc.buffer, 0, sizeof(calc.buffer));
        memset(&calc.prev, 0, sizeof(calc.prev));
        calc.is_memory = calc.usesep = calc.sci_in = FALSE; calc.esp = 0;
        open_layout(atoi(line));
        t = strtok(strchr(line, ';') + 1, " \r\n");
        for (; t; t = strtok(NULL, " \r\n")) {
            int c, f, to;
            if (*t == 'L') open_layout(atoi(t + 1));
            else if (*t == 'G') SendMessage(calc.hWnd, WM_COMMAND, IDM_VIEW_GROUP, 0);
            else if (*t == 'S') SendMessage(calc.hWnd, WM_COMMAND, IDC_BUTTON_STA, 0);
            else if (sscanf(t, "K%d,%d,%d", &c, &f, &to) == 3) {
                pick(IDC_COMBO_CATEGORY, conv_table[c].category);
                ConvAdjust(calc.hWnd, SendDlgItemMessage(calc.hWnd, IDC_COMBO_CATEGORY, CB_GETCURSEL, 0, 0));
                pick(IDC_COMBO_FROM, conv_table[c].items[f].unit);
                pick(IDC_COMBO_TO, conv_table[c].items[to].unit);
                SendMessage(calc.hWnd, WM_COMMAND, IDC_BUTTON_CONVERT, 0);
            } else {
                HWND h = GetDlgItem(calc.hWnd, atoi(t));
                if (h && IsWindowEnabled(h) && (GetWindowLong(h, GWL_STYLE) & WS_VISIBLE))
                {
                    int id = atoi(t);
                    /* same as a click, but without the button animation */
                    if (id == IDC_CHECK_INV || id == IDC_CHECK_HYP)
                        CheckDlgButton(calc.hWnd, id, !IsDlgButtonChecked(calc.hWnd, id));
                    else
                        SendMessage(calc.hWnd, WM_COMMAND, MAKEWPARAM(id, BN_CLICKED), (LPARAM)h);
                }
            }
            pump();
            show(out); fputc('\t', out);
        }
        fputc('\n', out); fflush(out);
    }
    fclose(out);
    TerminateProcess(GetCurrentProcess(), 0);
    return 0;
}
