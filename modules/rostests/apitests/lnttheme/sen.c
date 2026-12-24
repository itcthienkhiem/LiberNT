/*
 * PROJECT:     LiberNT API tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Tests the shipped Sen and Pha Le global themes and their dark versions
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#include <apitest.h>
#include <wingdi.h>
#include <winuser.h>
#include <winreg.h>
#include <libernt/lnttheme.h>

typedef HRESULT(WINAPI *PFN_ENUM)(LNT_ENUM_THEME_PROC, PVOID);
typedef HRESULT(WINAPI *PFN_APPLY)(PCWSTR);
typedef HRESULT(WINAPI *PFN_CLEAR)(VOID);
typedef HRESULT(WINAPI *PFN_MODE)(BOOL, PWSTR, UINT);

typedef struct _SEN_THEME
{
    PCWSTR Id;
    PCWSTR Name;
    PCWSTR Scheme;
    PCWSTR Style;
    PCWSTR Decoration;
    PCWSTR Wallpaper;
} SEN_THEME;

static const SEN_THEME Themes[] =
{
    { L"org.libernt.sen", L"Sen", L"Sen", L"sen", L"sen", L"Sen.jpg" },
    { L"org.libernt.sendark", L"Sen \x0110\x00EAm", L"SenDem", L"sen-dem", L"sen-dem", L"Sen Dem.jpg" },
    { L"org.libernt.phale", L"Pha L\x00EA", L"PhaLe", L"pha-le", L"pha-le", L"Pha Le.jpg" },
    { L"org.libernt.phaledark", L"Pha L\x00EA \x0110\x00EAm", L"PhaLeDem", L"pha-le-dem", L"pha-le-dem", L"Pha Le Dem.jpg" },
};

static BOOL CALLBACK
CountTheme(LNT_THEME_KIND Kind, PCWSTR Id, PCWSTR Name, PVOID Context)
{
    UINT *Seen = Context;

    for (UINT Index = 0; Index < _countof(Themes); Index++)
    {
        if (Kind == LntThemeKindGlobal && !lstrcmpW(Id, Themes[Index].Id) && !lstrcmpW(Name, Themes[Index].Name))
            Seen[Index]++;
    }
    return TRUE;
}

static VOID
CheckSelection(PCWSTR Theme, PCWSTR Value, PCWSTR Expected)
{
    WCHAR Text[MAX_PATH] = L"";
    DWORD Size = sizeof(Text);

    RegGetValueW(HKEY_CURRENT_USER, LNT_THEME_KEY, Value, RRF_RT_REG_SZ, NULL, Text, &Size);
    ok(!lstrcmpW(Text, Expected), "%ls: %ls is \"%ls\", expected \"%ls\"\n", Theme, Value, Text, Expected);
}

START_TEST(lntsen)
{
    HMODULE Engine = LoadLibraryW(L"lnttheme.dll");
    PFN_ENUM pEnum = Engine ? (PFN_ENUM)GetProcAddress(Engine, "LntThemeEnumThemes") : NULL;
    PFN_APPLY pApply = Engine ? (PFN_APPLY)GetProcAddress(Engine, "LntThemeApplyGlobalTheme") : NULL;
    PFN_CLEAR pClear = Engine ? (PFN_CLEAR)GetProcAddress(Engine, "LntThemeClearSelection") : NULL;
    PFN_MODE pMode = Engine ? (PFN_MODE)GetProcAddress(Engine, "LntThemeGetModeTheme") : NULL;
    WCHAR Before[MAX_PATH] = L"", Path[MAX_PATH], Light[MAX_PATH], Dark[MAX_PATH];
    DWORD Size = sizeof(Before);
    UINT Seen[_countof(Themes)] = { 0 };

    if (!pEnum || !pApply || !pClear || !pMode)
    {
        skip("The theme engine is not available\n");
        return;
    }
    RegGetValueW(HKEY_CURRENT_USER, LNT_THEME_KEY, LNT_THEME_VALUE_GLOBAL, RRF_RT_REG_SZ, NULL, Before, &Size);
    ok(pEnum(CountTheme, Seen) == S_OK, "The themes could not be listed\n");

    for (UINT Index = 0; Index < _countof(Themes); Index++)
    {
        const SEN_THEME *Theme = &Themes[Index];

        ok(Seen[Index] == 1, "%ls is listed %u times\n", Theme->Id, Seen[Index]);
        ok(pApply(Theme->Id) == S_OK, "%ls could not be applied\n", Theme->Id);
        CheckSelection(Theme->Id, LNT_THEME_VALUE_GLOBAL, Theme->Id);
        CheckSelection(Theme->Id, LNT_THEME_VALUE_COLORS, Theme->Scheme);
        CheckSelection(Theme->Id, LNT_THEME_VALUE_STYLE, Theme->Style);
        CheckSelection(Theme->Id, LNT_THEME_VALUE_WIDGETS, Theme->Scheme);
        CheckSelection(Theme->Id, LNT_THEME_VALUE_DECORATION, Theme->Decoration);
        ok(pMode(FALSE, Light, _countof(Light)) == S_OK && !lstrcmpW(Light, Themes[Index & ~1u].Id),
           "%ls does not name its light version\n", Theme->Id);
        ok(pMode(TRUE, Dark, _countof(Dark)) == S_OK && !lstrcmpW(Dark, Themes[Index | 1].Id),
           "%ls does not name its dark version\n", Theme->Id);
        GetWindowsDirectoryW(Path, _countof(Path));
        lstrcatW(Path, L"\\Web\\Wallpaper\\");
        lstrcatW(Path, Theme->Wallpaper);
        ok(GetFileAttributesW(Path) != INVALID_FILE_ATTRIBUTES, "%ls is missing\n", Path);
    }
    if (*Before)
        pApply(Before);
    else
        pClear();
    FreeLibrary(Engine);
}
