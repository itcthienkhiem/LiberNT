/*
 * PROJECT:     LiberNT API tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     A running program follows a switch between a light and a dark global theme
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#include <apitest.h>
#include <wingdi.h>
#include <winuser.h>
#include <winreg.h>
#include <uxtheme.h>
#include <vssym32.h>
#include <libernt/colorscheme.h>
#include <libernt/lnttheme.h>

typedef HRESULT(WINAPI *PFN_APPLY)(PCWSTR);
typedef HRESULT(WINAPI *PFN_CLEAR)(VOID);

typedef struct _LISTENER
{
    HANDLE Ready;
    HWND Window;
    LONG ColorSets;
    LONG DwmSettings;
} LISTENER;

static LISTENER Listener;

static LRESULT CALLBACK
ListenerProc(HWND Window, UINT Message, WPARAM wParam, LPARAM lParam)
{
    switch (Message)
    {
        case WM_SETTINGCHANGE:
            if (lParam && !lstrcmpiW((PCWSTR)lParam, L"ImmersiveColorSet"))
                InterlockedIncrement(&Listener.ColorSets);
            if (lParam && !lstrcmpiW((PCWSTR)lParam, REACTOS_DWM_SETTINGS_KEY))
                InterlockedIncrement(&Listener.DwmSettings);
            break;
        case WM_CLOSE:
            DestroyWindow(Window);
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(Window, Message, wParam, lParam);
}

static DWORD WINAPI
ListenerThread(PVOID Context)
{
    WNDCLASSW Class = { 0 };
    MSG Message;

    Class.lpfnWndProc = ListenerProc;
    Class.hInstance = GetModuleHandleW(NULL);
    Class.lpszClassName = L"LntModeSwitchListener";
    RegisterClassW(&Class);
    Listener.Window = CreateWindowW(Class.lpszClassName, L"", WS_POPUP, 0, 0, 1, 1, NULL, NULL, Class.hInstance, NULL);
    SetEvent(Listener.Ready);
    while (Listener.Window && GetMessageW(&Message, NULL, 0, 0) > 0)
        DispatchMessageW(&Message);
    return 0;
}

static INT
Brightness(COLORREF Color)
{
    return (GetRValue(Color) * 299 + GetGValue(Color) * 587 + GetBValue(Color) * 114) / 1000;
}

static VOID
CheckPage(PCWSTR Id, BOOL Dark)
{
    HTHEME Tab = OpenThemeData(NULL, L"Tab");
    HDC Screen = GetDC(NULL), Dc = CreateCompatibleDC(Screen);
    HBITMAP Bitmap = CreateCompatibleBitmap(Screen, 10, 600);
    HGDIOBJ Old = SelectObject(Dc, Bitmap);
    RECT Rect = { 0, 0, 10, 600 };
    COLORREF Page, Text = GetSysColor(COLOR_WINDOWTEXT);

    ok(Tab != NULL, "%ls: the tab class could not be opened: %lu\n", Id, GetLastError());
    if (Tab)
    {
        FillRect(Dc, &Rect, GetSysColorBrush(COLOR_3DFACE));
        ok_hr(DrawThemeBackground(Tab, Dc, TABP_BODY, 0, &Rect, NULL), S_OK);
        Page = GetPixel(Dc, 5, 300);
        ok(abs(Brightness(Page) - Brightness(Text)) >= 100, "%ls: text %06lx is unreadable on page %06lx\n", Id, Text,
           Page);
        ok((Brightness(Page) < 128) == Dark, "%ls: the page is %06lx\n", Id, Page);
        CloseThemeData(Tab);
    }
    SelectObject(Dc, Old);
    DeleteObject(Bitmap);
    DeleteDC(Dc);
    ReleaseDC(NULL, Screen);
}

START_TEST(lntmodeswitch)
{
    static const struct
    {
        PCWSTR Id;
        BOOL Dark;
    } Steps[] =
    {
        { L"org.libernt.phaledark", TRUE },
        { L"org.libernt.phale", FALSE },
        { L"org.libernt.phaledark", TRUE },
        { L"org.libernt.phale", FALSE },
    };
    HMODULE Engine = LoadLibraryW(L"lnttheme.dll");
    PFN_APPLY pApply = Engine ? (PFN_APPLY)GetProcAddress(Engine, "LntThemeApplyGlobalTheme") : NULL;
    PFN_CLEAR pClear = Engine ? (PFN_CLEAR)GetProcAddress(Engine, "LntThemeClearSelection") : NULL;
    WCHAR Before[MAX_PATH] = L"";
    DWORD Size = sizeof(Before);
    HANDLE Thread;

    SetLastError(ERROR_SUCCESS);
    ok(!SendNotifyMessageW(GetDesktopWindow(), WM_SETTINGCHANGE, 0, (LPARAM)L"LntModeSwitch"),
       "A string was accepted for a message nobody waits for\n");
    ok_err(ERROR_MESSAGE_SYNC_ONLY);
    if (!pApply || !pClear)
    {
        skip("The theme engine is not available\n");
        return;
    }
    if (!IsThemeActive())
    {
        skip("Visual styles are not active\n");
        return;
    }
    RegGetValueW(HKEY_CURRENT_USER, LNT_THEME_KEY, LNT_THEME_VALUE_GLOBAL, RRF_RT_REG_SZ, NULL, Before, &Size);
    Listener.Ready = CreateEventW(NULL, FALSE, FALSE, NULL);
    Thread = CreateThread(NULL, 0, ListenerThread, NULL, 0, NULL);
    ok(Listener.Ready && Thread, "The listener could not be started: %lu\n", GetLastError());
    if (!Listener.Ready || !Thread)
        return;
    WaitForSingleObject(Listener.Ready, INFINITE);
    ok(Listener.Window != NULL, "The listener has no window\n");

    for (UINT Index = 0; Listener.Window && Index < _countof(Steps); Index++)
    {
        InterlockedExchange(&Listener.ColorSets, 0);
        InterlockedExchange(&Listener.DwmSettings, 0);
        ok_hr(pApply(Steps[Index].Id), S_OK);
        ok(InterlockedCompareExchange(&Listener.ColorSets, 0, 0) > 0, "%ls: no window was told of the new colors\n",
           Steps[Index].Id);
        ok(InterlockedCompareExchange(&Listener.DwmSettings, 0, 0) > 0, "%ls: no window was told of the new scheme\n",
           Steps[Index].Id);
        CheckPage(Steps[Index].Id, Steps[Index].Dark);
    }

    if (*Before)
        pApply(Before);
    else
        pClear();
    if (Listener.Window)
        SendMessageW(Listener.Window, WM_CLOSE, 0, 0);
    WaitForSingleObject(Thread, INFINITE);
    CloseHandle(Thread);
    CloseHandle(Listener.Ready);
    FreeLibrary(Engine);
}
