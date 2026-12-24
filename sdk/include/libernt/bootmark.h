/*
 * PROJECT:     LiberNT boot graphics
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     System mark shared by the boot manager and the kernel boot screen
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#pragma once

#define BOOT_MARK_WIDTH   392
#define BOOT_MARK_HEIGHT  320
#define BOOT_MARK_SHARDS  4
#define BOOT_MARK_CORNERS 4
#define BOOT_MARK_SAMPLES 8

typedef struct _BOOT_MARK_POINT
{
    LONG X;
    LONG Y;
} BOOT_MARK_POINT;

static const BOOT_MARK_POINT BootMarkShards[BOOT_MARK_SHARDS][BOOT_MARK_CORNERS] =
{
    { {  36,   0 }, { 132,   0 }, {  96, 320 }, {   0, 320 } },
    { { 146, 156 }, { 258,   0 }, { 380,   0 }, { 210, 196 } },
    { { 226, 212 }, { 296, 132 }, { 392, 320 }, { 280, 320 } },
    { { 116, 260 }, { 164, 212 }, { 212, 260 }, { 164, 308 } },
};

static __inline ULONG
BootMarkHeight(ULONG Width)
{
    return (BOOT_MARK_HEIGHT * Width + BOOT_MARK_WIDTH / 2) / BOOT_MARK_WIDTH;
}

/* Coverage from 0 to 255 of one pixel of a mark Width pixels wide */
static __inline ULONG
BootMarkCoverage(
    _In_ ULONG Width,
    _In_ LONG X,
    _In_ LONG Y)
{
    const LONG Unit = (LONG)Width * BOOT_MARK_SAMPLES * 2;
    ULONG Hits = 0, Sample, Shard, Corner;

    for (Sample = 0; Sample < BOOT_MARK_SAMPLES * BOOT_MARK_SAMPLES; Sample++)
    {
        LONG Px = (X * BOOT_MARK_SAMPLES * 2 + (LONG)(Sample % BOOT_MARK_SAMPLES) * 2 + 1) * BOOT_MARK_WIDTH;
        LONG Py = (Y * BOOT_MARK_SAMPLES * 2 + (LONG)(Sample / BOOT_MARK_SAMPLES) * 2 + 1) * BOOT_MARK_WIDTH;

        for (Shard = 0; Shard < BOOT_MARK_SHARDS; Shard++)
        {
            for (Corner = 0; Corner < BOOT_MARK_CORNERS; Corner++)
            {
                const BOOT_MARK_POINT *From = &BootMarkShards[Shard][Corner];
                const BOOT_MARK_POINT *To = &BootMarkShards[Shard][(Corner + 1) % BOOT_MARK_CORNERS];
                LONGLONG Side = (LONGLONG)(To->X - From->X) * (Py - From->Y * Unit) -
                                (LONGLONG)(To->Y - From->Y) * (Px - From->X * Unit);

                if (Side < 0)
                    break;
            }
            if (Corner == BOOT_MARK_CORNERS)
            {
                Hits++;
                break;
            }
        }
    }
    return Hits * 255 / (BOOT_MARK_SAMPLES * BOOT_MARK_SAMPLES);
}
