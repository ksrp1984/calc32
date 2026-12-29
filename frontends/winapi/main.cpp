#include "app.h"
#include "layout.h"
#include "mainwindow.h"
#include "system.h"

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
    const Drawing drawing;
    bool restart;
    {
        RegistrySettings settings;
        WinClipboard clipboard;
        MainWindow window(calc32::scales[calc32::scaleFromKey(settings.value("scale"))]);
        calc32::App calculator(window, clipboard, settings, windowsSystem());
        calculator.start();
        window.show();
        MSG m;
        while (GetMessageW(&m, nullptr, 0, 0) > 0) {
            if (window.translate(m)) continue;
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        restart = window.restartRequested();
    }
    if (restart) {
        STARTUPINFOW start {};
        start.cb = sizeof start;
        PROCESS_INFORMATION process {};
        std::wstring line = GetCommandLineW();
        if (CreateProcessW(nullptr, &line[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &start, &process)) { CloseHandle(process.hThread); CloseHandle(process.hProcess); }
    }
    return 0;
}
