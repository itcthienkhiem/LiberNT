/*
 * PROJECT:     LiberNT host-native tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     The first desktop shown is painted with the boot screen, unless the boot video driver still draws it
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#include "subsystems/win/win32k/user/ntuser/desktop.c"
#include <hostrt.h>

PSERVERINFO gpsi;

static BOOLEAN BootVideoOwnsDisplay;
static int Step, Taken, Shown, Painted;

BOOLEAN NTAPI InbvCheckDisplayOwnership(VOID) { return BootVideoOwnsDisplay; }
VOID SpiSetBootScreenWallpaper(VOID) { Taken = ++Step; }

BOOLEAN FASTCALL co_WinPosSetWindowPos(PWND Window, HWND After, INT x, INT y, INT cx, INT cy, UINT Flags)
{
    Shown = ++Step;
    return TRUE;
}

BOOL FASTCALL co_UserRedrawWindow(PWND Window, const RECTL *Rect, PREGION Region, ULONG Flags)
{
    Painted = ++Step;
    return TRUE;
}

static void Show(BOOLEAN Owned, BOOL Redraw)
{
    static SERVERINFO ServerInfo;
    static DESKTOPINFO Info;
    static DESKTOP Desktop;
    static WND Window;

    gpsi = &ServerInfo;
    Info.spwnd = &Window;
    Desktop.pDeskInfo = &Info;
    BootVideoOwnsDisplay = Owned;
    Step = Taken = Shown = Painted = 0;
    co_IntShowDesktop(&Desktop, 1024, 768, Redraw);
}

int main(void)
{
    Show(FALSE, TRUE);
    HOST_CHECK_MSG(Taken == 1, "the desktop is painted without the boot screen");
    HOST_CHECK(Shown == Step - 1 && Painted == Step);
    Show(FALSE, FALSE);
    HOST_CHECK_MSG(Taken == 1, "the desktop is shown without the boot screen");
    HOST_CHECK(Shown == Step && Painted == 0);
    Show(TRUE, TRUE);
    HOST_CHECK_MSG(Taken == 0, "the boot screen is taken while the boot video driver draws it");
    HOST_CHECK(Shown == 1 && Painted == 2);
    return HOST_CHECK_DONE();
}
