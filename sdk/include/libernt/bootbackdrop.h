/*
 * PROJECT:     LiberNT Boot Screen
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Background shared by the boot manager and the kernel boot screen
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#pragma once

#define BOOT_BACKDROP_ONE       1024
#define BOOT_BACKDROP_LEVEL     16
#define BOOT_BACKDROP_LEVEL_MAX (255 * BOOT_BACKDROP_LEVEL)

typedef struct _BOOT_BACKDROP_ROW
{
    ULONG Left[3];
    ULONG Right[3];
} BOOT_BACKDROP_ROW, *PBOOT_BACKDROP_ROW;

static const UCHAR BootBackdropCorners[2][2][3] =
{
    { { 40, 44, 138 }, { 104, 62, 196 } },
    { { 28, 98, 206 }, { 196, 92, 178 } },
};

static const UCHAR BootBackdropDither[4][4] =
{
    { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 },
};

static __inline
VOID
BootBackdropRow(
    _In_ ULONG y,
    _In_ ULONG Height,
    _Out_ PBOOT_BACKDROP_ROW Row)
{
    ULONG v = (ULONG)((ULONGLONG)y * BOOT_BACKDROP_ONE / Height), Part;

    for (Part = 0; Part < 3; Part++)
    {
        Row->Left[Part] = BootBackdropCorners[0][0][Part] * (BOOT_BACKDROP_ONE - v) +
                          BootBackdropCorners[1][0][Part] * v;
        Row->Right[Part] = BootBackdropCorners[0][1][Part] * (BOOT_BACKDROP_ONE - v) +
                           BootBackdropCorners[1][1][Part] * v;
    }
}

static __inline
VOID
BootBackdropShade(
    _In_ const BOOT_BACKDROP_ROW *Row,
    _In_ ULONG x,
    _In_ ULONG Width,
    _Out_writes_(3) PULONG Color)
{
    ULONG u = x * BOOT_BACKDROP_ONE / Width, Part;

    for (Part = 0; Part < 3; Part++)
    {
        Color[Part] = (Row->Left[Part] * (BOOT_BACKDROP_ONE - u) + Row->Right[Part] * u) /
                      (BOOT_BACKDROP_ONE * BOOT_BACKDROP_ONE / BOOT_BACKDROP_LEVEL);
    }
}

static __inline
ULONG
BootBackdropByte(
    _In_ ULONG Level,
    _In_ ULONG x,
    _In_ ULONG y)
{
    ULONG Value = (Level + BootBackdropDither[y & 3][x & 3]) / BOOT_BACKDROP_LEVEL;

    return (Value > 255) ? 255 : Value;
}
