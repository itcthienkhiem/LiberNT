/*
 * PROJECT:     LiberNT Kernel
 * LICENSE:     GPL-3.0-or-later (https://spdx.org/licenses/GPL-3.0-or-later)
 * PURPOSE:     UEFI GOP-specific boot UI helpers
 * COPYRIGHT:   Copyright 2026 Ahmed ARIF (arif.ing@outlook.com)
 */

#include <ntoskrnl.h>
#define NDEBUG
#include <debug.h>
#include <drivers/bootvid/bootvid.h>
#include "logo.h"
#include "resource.h"
#include "inbvgop.h"
#include <libernt/bootbackdrop.h>
#include <libernt/bootmark.h>


#ifndef BI_RGB
#define BI_RGB 0
#endif
#ifndef BI_BITFIELDS
#define BI_BITFIELDS 3
#endif
#define INBV_WORDMARK_SCALE_NUM     2
#define INBV_WORDMARK_SCALE_DEN     5
#define INBV_WORDMARK_TOP_VPOS      0.08f
#define INBV_WORDMARK_BGRT_SAFE_TOP 0.35f
#define INBV_CENTERMARK_VPOS        0.625f

#define INBV_LOGO_FRAME_MS          30
#define INBV_LOGO_DEFAULT_INCREMENT 100000UL
#define INBV_LOGO_POOL_TAG          'oLbI'
#define INBV_LOGO_WIDTH             51
#define INBV_LOGO_TOP_WIDTH         64
#define INBV_LOGO_LIFT              20
#define INBV_LOGO_PROGRESS_MAX      10000
#define INBV_LOGO_PROGRESS_CEILING  9500
#define INBV_LOGO_PROGRESS_SHARE    5
#define INBV_LOGO_PROGRESS_RATE     16000
#define INBV_LOGO_LOOP_CYCLE_MS     2500
#define INBV_LOGO_SHADE_DEPTH       176
#define INBV_LOGO_RED               0xE0
#define INBV_LOGO_GREEN             0xE0
#define INBV_LOGO_BLUE              0xE0

#define INBV_SCENE_HEIGHT           620
#define INBV_SCENE_MARK_WIDTH       128
#define INBV_SCENE_AREA             2500000
#define INBV_SCENE_SAMPLES          640000
#define INBV_BACKDROP_CHUNK         256
#define INBV_SCENE_RIBBONS          5
#define INBV_SCENE_COLORS           5
#define INBV_SCENE_TURN             1024
#define INBV_SCENE_ONE              4096
#define INBV_SCENE_FADE_IN_MS       900
#define INBV_SCENE_IDLE_SHARE       3
#define INBV_SCENE_BLIT_ROWS        32
#define INBV_SCENE_PIXEL_MAX        (255 * 16)

typedef struct _INBV_GOP_RECT
{
    ULONG X;
    ULONG Y;
    ULONG Width;
    ULONG Height;
} INBV_GOP_RECT, *PINBV_GOP_RECT;

typedef struct _INBV_LOGO_LIGHT
{
    LONG Edge;
    LONG Shade;
} INBV_LOGO_LIGHT, *PINBV_LOGO_LIGHT;

typedef struct _INBV_SCENE_RIBBON
{
    LONG Base;
    LONG Swing;
    LONG Ripple;
    LONG Bends;
    LONG Waves;
    LONG Phase;
    LONG Drift;
    LONG Flow;
} INBV_SCENE_RIBBON;

static const INBV_SCENE_RIBBON InbvSceneRibbons[INBV_SCENE_RIBBONS] =
{
    { 330, 150, 34,  620, 1500, 100,   62, -110 },
    { 420, 130, 40,  700, 1300, 330,  -54,   90 },
    { 500, 140, 30,  560, 1700, 560,   70,   74 },
    { 590, 110, 44,  760, 1200, 800,  -66,  -84 },
    { 670,  90, 36,  640, 1450, 230,   58,  100 },
};

static const UCHAR InbvSceneColors[INBV_SCENE_COLORS][3] =
{
    { 32, 176, 240 }, { 38, 92, 255 }, { 116, 62, 246 }, { 226, 60, 168 }, { 255, 122, 92 },
};

typedef struct _INBV_SCENE_COLUMN
{
    LONG Curve[INBV_SCENE_RIBBONS];
    USHORT Color[INBV_SCENE_RIBBONS][3];
} INBV_SCENE_COLUMN, *PINBV_SCENE_COLUMN;

typedef struct _INBV_LOGO_STATE
{
    ULONG Left, Top;
    ULONG Width, Height;
    ULONG MarkLeft, MarkTop;
    ULONG MarkWidth, MarkHeight;
    ULONG Ribbons;
    ULONG Step;
    ULONG DecayEnd;
    PINBV_SCENE_COLUMN Columns;
    PUSHORT Decay;
    PUCHAR Mask;
    PUCHAR Rim;
    ULONGLONG FrameInterval;
    PULONG Frame;
} INBV_LOGO_STATE;

typedef struct _INBV_BACKDROP
{
    BOOLEAN Active;
    ULONG Width, Height;
    ULONG Channel[3][256];
} INBV_BACKDROP;

typedef struct _INBV_STATUS_LINE
{
    ULONG Top;
    ULONG Height;
    ULONG Width;
    ULONG CharWidth;
    ULONG PixelTop;
    ULONG PixelHeight;
    ULONG PixelWidth;
    PUCHAR Coverage;
    PULONG Row;
    ULONG Lut[256];
    BOOLEAN Ready;
} INBV_STATUS_LINE;

static INBV_LOGO_STATE g_Logo;
static INBV_STATUS_LINE g_Status;
static INBV_BACKDROP g_Backdrop;
static LONG    g_LogoTarget;
static KEVENT  g_LogoStop;
static KEVENT  g_LogoDone;
static BOOLEAN g_LogoReady = FALSE;

static VOID
InbvGopBackdropDraw(
    _In_ ULONG Top,
    _In_ ULONG Bottom)
{
    ULONG Line[INBV_BACKDROP_CHUNK], Color[3], Width, x, y, i;
    BOOT_BACKDROP_ROW Row;

    ASSERT(g_Backdrop.Active);

    for (y = Top; y < min(Bottom, g_Backdrop.Height); y++)
    {
        BootBackdropRow(y, g_Backdrop.Height, &Row);
        for (x = 0; x < g_Backdrop.Width; x += Width)
        {
            Width = min(g_Backdrop.Width - x, INBV_BACKDROP_CHUNK);
            for (i = 0; i < Width; i++)
            {
                BootBackdropShade(&Row, x + i, g_Backdrop.Width, Color);
                Line[i] = g_Backdrop.Channel[0][BootBackdropByte(Color[0], x + i, y)] |
                          g_Backdrop.Channel[1][BootBackdropByte(Color[1], x + i, y)] |
                          g_Backdrop.Channel[2][BootBackdropByte(Color[2], x + i, y)];
            }
            VidBufferToScreenBlt((PUCHAR)Line, x, y, Width, 1, Width * sizeof(ULONG));
        }
    }
}

static VOID
InbvGopFillStatusBand(VOID)
{
    if (g_Backdrop.Active)
    {
        InbvGopBackdropDraw(g_Status.PixelTop, g_Status.PixelTop + g_Status.PixelHeight + 1);
        return;
    }
    VidSolidColorFill(0, g_Status.Top, g_Status.Width - 1, g_Status.Top + g_Status.Height - 1, BV_COLOR_BLACK);
}

static VOID
InbvGopStatusFree(
    _In_opt_ PUCHAR Coverage,
    _In_opt_ PULONG Row)
{
    if (Coverage)
        ExFreePoolWithTag(Coverage, INBV_LOGO_POOL_TAG);
    if (Row)
        ExFreePoolWithTag(Row, INBV_LOGO_POOL_TAG);
    g_Status.Coverage = NULL;
    g_Status.Row = NULL;
}

extern VOID NTAPI InbvAcquireLock(VOID);
extern VOID NTAPI InbvReleaseLock(VOID);

CODE_SEG("INIT")
static
BOOLEAN
InbvGopQueryInfo(
    _Out_ LOADER_PARAMETER_FRAMEBUFFER *FbInfo)
{
    if (!FbInfo)
        return FALSE;

    RtlZeroMemory(FbInfo, sizeof(*FbInfo));

    if (!InbvGetGopFrameBufferInfo(FbInfo))
        return FALSE;

    if (FbInfo->FrameBufferSize == 0 ||
        FbInfo->HorizontalResolution == 0 ||
        FbInfo->VerticalResolution == 0)
    {
        return FALSE;
    }

    return TRUE;
}

static ULONG InbvMaskShift(ULONG Mask)
{
    ULONG Shift = 0;
    if (!Mask) return 0;
    while ((Mask & 1) == 0) { Shift++; Mask >>= 1; }
    return Shift;
}

static ULONG InbvMaskMax(ULONG Mask)
{
    ULONG Value = 0;
    while (Mask) { Value = (Value << 1) | 1; Mask >>= 1; }
    return Value;
}

static ULONG InbvPackColor(ULONG RedMask, ULONG GreenMask, ULONG BlueMask,
                           ULONG RedShift, ULONG GreenShift, ULONG BlueShift,
                           ULONG RedMax, ULONG GreenMax, ULONG BlueMax,
                           UCHAR r, UCHAR g, UCHAR b)
{
    ULONG R = RedMask   ? ((ULONG)r * RedMax   + 127) / 255 : 0;
    ULONG G = GreenMask ? ((ULONG)g * GreenMax + 127) / 255 : 0;
    ULONG B = BlueMask  ? ((ULONG)b * BlueMax  + 127) / 255 : 0;
    return (RedMask   ? ((R << RedShift)   & RedMask)   : 0) |
           (GreenMask ? ((G << GreenShift) & GreenMask) : 0) |
           (BlueMask  ? ((B << BlueShift)  & BlueMask)  : 0);
}

static ULONG
InbvGopNormalizeDpi(ULONG Dpi)
{
    if (Dpi < LOADER_PARAMETER_FRAMEBUFFER_DPI_MIN || Dpi > LOADER_PARAMETER_FRAMEBUFFER_DPI_MAX)
    {
        return LOADER_PARAMETER_FRAMEBUFFER_DPI_DEFAULT;
    }

    return Dpi;
}

static ULONG
InbvGopScaleForDpi(ULONG Value, ULONG Dpi)
{
    return (ULONG)(((ULONGLONG)Value * InbvGopNormalizeDpi(Dpi) +
                    LOADER_PARAMETER_FRAMEBUFFER_DPI_DEFAULT / 2) /
                   LOADER_PARAMETER_FRAMEBUFFER_DPI_DEFAULT);
}

static BOOLEAN
InbvGopValidateWordmarkHeader(_In_ const BITMAPINFOHEADER *Header)
{
    if (!Header ||
        Header->biSize < sizeof(BITMAPINFOHEADER) ||
        Header->biPlanes != 1 ||
        Header->biWidth <= 0 ||
        Header->biHeight == 0 ||
        Header->biHeight == (LONG)MINLONG)
    {
        return FALSE;
    }

    if (Header->biBitCount == 4)
        return Header->biCompression == BI_RGB;

    if (Header->biBitCount == 32)
    {
        return Header->biCompression == BI_RGB || Header->biCompression == BI_BITFIELDS;
    }

    return FALSE;
}

static
BOOLEAN
InbvGopComputeWordmarkRect(
    _In_ ULONG ScreenWidth,
    _In_ ULONG ScreenHeight,
    _In_ ULONG Dpi,
    _Out_ PINBV_GOP_RECT Rect)
{
    PBITMAPINFOHEADER Header;
    ULONG SrcWidth, SrcHeight;
    ULONG DstWidth, DstHeight;
    ULONG MaxWidth, SafeBottom;

    if (!Rect)
        return FALSE;

    Header = (PBITMAPINFOHEADER)InbvGetResourceAddress(IDB_GOP_LOGO);
    if (!InbvGopValidateWordmarkHeader(Header))
        return FALSE;

    SrcWidth = (ULONG)Header->biWidth;
    SrcHeight = (Header->biHeight < 0) ? (ULONG)(-Header->biHeight) : (ULONG)Header->biHeight;
    if (!SrcWidth || !SrcHeight)
        return FALSE;

    DstWidth = (ULONG)(((ULONGLONG)SrcWidth * INBV_WORDMARK_SCALE_NUM +
                        INBV_WORDMARK_SCALE_DEN / 2) /
                       INBV_WORDMARK_SCALE_DEN);
    DstWidth = InbvGopScaleForDpi(DstWidth, Dpi);
    if (DstWidth == 0)
        DstWidth = 1;

    DstHeight = (ULONG)(((ULONGLONG)SrcHeight * INBV_WORDMARK_SCALE_NUM +
                         INBV_WORDMARK_SCALE_DEN / 2) /
                        INBV_WORDMARK_SCALE_DEN);
    DstHeight = InbvGopScaleForDpi(DstHeight, Dpi);
    if (DstHeight == 0)
        DstHeight = 1;

    /*
     * Preserve the logo aspect ratio if an extreme configured scale would
     * overlap the display edge or the firmware-logo safe area.
     */
    MaxWidth = max((ScreenWidth * 9) / 10, 1UL);
    SafeBottom = max((ULONG)(ScreenHeight * INBV_WORDMARK_BGRT_SAFE_TOP), 1UL);
    if (DstWidth > MaxWidth)
    {
        DstHeight = max((ULONG)(((ULONGLONG)DstHeight * MaxWidth) / DstWidth), 1UL);
        DstWidth = MaxWidth;
    }
    if (DstHeight > SafeBottom)
    {
        DstWidth = max((ULONG)(((ULONGLONG)DstWidth * SafeBottom) / DstHeight), 1UL);
        DstHeight = SafeBottom;
    }

    Rect->Width = DstWidth;
    Rect->Height = DstHeight;
    Rect->X = (ScreenWidth > DstWidth) ? ((ScreenWidth - DstWidth) / 2) : 0;

    {
        ULONG TopMargin = (ULONG)(ScreenHeight * INBV_WORDMARK_TOP_VPOS + 0.5f);
        if (TopMargin + DstHeight > SafeBottom)
            TopMargin = (SafeBottom > DstHeight) ? (SafeBottom - DstHeight) : 0;
        if (TopMargin + DstHeight > ScreenHeight)
            TopMargin = (ScreenHeight > DstHeight) ? (ScreenHeight - DstHeight) : 0;
        Rect->Y = TopMargin;
    }
    return TRUE;
}

static VOID
InbvGopLogoResetState(VOID)
{
    if (g_Logo.Frame)
        ExFreePoolWithTag(g_Logo.Frame, INBV_LOGO_POOL_TAG);
    if (g_Logo.Columns)
        ExFreePoolWithTag(g_Logo.Columns, INBV_LOGO_POOL_TAG);
    if (g_Logo.Decay)
        ExFreePoolWithTag(g_Logo.Decay, INBV_LOGO_POOL_TAG);
    if (g_Logo.Mask)
        ExFreePoolWithTag(g_Logo.Mask, INBV_LOGO_POOL_TAG);
    RtlZeroMemory(&g_Logo, sizeof(g_Logo));
}

static BOOLEAN
InbvGopLogoBlit(VOID)
{
    const INBV_LOGO_STATE *S = &g_Logo;

    ULONG Row, Rows;

    for (Row = 0; Row < S->Height; Row += Rows)
    {
        Rows = min(S->Height - Row, INBV_SCENE_BLIT_ROWS);
        InbvAcquireLock();
        if (!InbvIsBootDriverInstalled() ||
            InbvGetDisplayState() != INBV_DISPLAY_STATE_OWNED)
        {
            InbvReleaseLock();
            return FALSE;
        }
        VidBufferToScreenBlt((PUCHAR)(S->Frame + (SIZE_T)Row * S->Width), S->Left, S->Top + Row,
                             S->Width, Rows, S->Width * sizeof(ULONG));
        InbvReleaseLock();
    }
    return TRUE;
}

static VOID
InbvGopLogoFill(
    _In_ ULONG Progress,
    _Out_ PINBV_LOGO_LIGHT Light)
{
    ASSERT(Progress <= INBV_LOGO_PROGRESS_MAX);

    Light->Edge = (LONG)((ULONGLONG)g_Logo.MarkHeight * 256 * (INBV_LOGO_PROGRESS_MAX - Progress) /
                         INBV_LOGO_PROGRESS_MAX);
    Light->Shade = -(LONG)(g_Logo.MarkWidth * 256);
}

static VOID
InbvGopLogoSweep(
    _In_ ULONGLONG Elapsed,
    _Out_ PINBV_LOGO_LIGHT Light)
{
    const ULONGLONG Cycle = (ULONGLONG)INBV_LOGO_LOOP_CYCLE_MS * 10000;
    const LONG Band = (LONG)(g_Logo.MarkWidth * 256 / 3);
    const LONG Travel = (LONG)((g_Logo.MarkWidth + g_Logo.MarkHeight) * 256) + 2 * Band;

    Light->Edge = 0;
    Light->Shade = (LONG)((Elapsed % Cycle) * (ULONG)Travel / Cycle) - Band;
}

static ULONG
InbvGopLogoLit(
    _In_ const INBV_LOGO_LIGHT *Light,
    _In_ LONG x,
    _In_ LONG y)
{
    const LONG Band = (LONG)(g_Logo.MarkWidth * 256 / 3);
    LONG Lit = min(max((y + 1) * 256 - Light->Edge, 0), 255);
    LONG Distance = (x + (LONG)g_Logo.MarkHeight - 1 - y) * 256 - Light->Shade;

    if (Distance < 0)
        Distance = -Distance;
    if (Distance < Band)
        Lit -= Lit * (INBV_LOGO_SHADE_DEPTH * (Band - Distance) / Band) / 255;

    ASSERT(Lit >= 0 && Lit <= 255);
    return (ULONG)Lit;
}

static LONG
InbvGopSceneSine(LONG Angle)
{
    const LONG Half = INBV_SCENE_TURN / 2;
    LONG Part, Value;

    Angle &= INBV_SCENE_TURN - 1;
    Part = Angle % Half;
    Part = Part * (Half - Part);
    Value = (LONG)((LONGLONG)16 * Part * INBV_SCENE_ONE / (5 * Half * Half - 4 * Part));
    return (Angle < Half) ? Value : -Value;
}

static LONG
InbvGopSceneSmooth(LONG Value)
{
    Value = min(max(Value, 0), INBV_SCENE_ONE);
    return (LONG)(((LONGLONG)Value * Value * (3 * INBV_SCENE_ONE - 2 * Value)) /
                  ((LONGLONG)INBV_SCENE_ONE * INBV_SCENE_ONE));
}

static VOID
InbvGopSceneAdvance(
    _In_ ULONG Time)
{
    const INBV_LOGO_STATE *S = &g_Logo;
    LONG FadeIn = InbvGopSceneSmooth((LONG)min((ULONGLONG)Time * INBV_SCENE_ONE / INBV_SCENE_FADE_IN_MS,
                                               (ULONGLONG)INBV_SCENE_ONE));
    LONG Turn[INBV_SCENE_RIBBONS], Flow[INBV_SCENE_RIBBONS];
    ULONG x, i, Part;

    for (i = 0; i < S->Ribbons; i++)
    {
        Turn[i] = (LONG)(((LONGLONG)Time * InbvSceneRibbons[i].Drift / 1000) % INBV_SCENE_TURN);
        Flow[i] = (LONG)(((LONGLONG)Time * InbvSceneRibbons[i].Flow / 1000) % INBV_SCENE_TURN);
    }

    for (x = 0; x < S->Width; x++)
    {
        PINBV_SCENE_COLUMN Column = &S->Columns[x];
        LONG u = (LONG)(x * INBV_SCENE_TURN / S->Width);

        for (i = 0; i < S->Ribbons; i++)
        {
            const INBV_SCENE_RIBBON *Ribbon = &InbvSceneRibbons[i];
            LONG Position, Tone, Index, Gain;

            Position = Ribbon->Base * INBV_SCENE_ONE +
                       Ribbon->Swing * InbvGopSceneSine(u * Ribbon->Bends / 1024 + Ribbon->Phase + Turn[i]) +
                       Ribbon->Ripple * InbvGopSceneSine(u * Ribbon->Waves / 1024 - Ribbon->Phase + Flow[i]);
            Column->Curve[i] = (LONG)((LONGLONG)Position * S->Height / (INBV_SCENE_ONE * 4));

            Tone = (INBV_SCENE_ONE + InbvGopSceneSine(u * 5 / 8 + Ribbon->Phase * 2 + Flow[i])) *
                   (INBV_SCENE_COLORS - 1) / 2;
            Index = min(Tone / INBV_SCENE_ONE, INBV_SCENE_COLORS - 2);
            Tone -= Index * INBV_SCENE_ONE;

            Gain = INBV_SCENE_ONE * 5 / 8 + InbvGopSceneSine(u * 7 / 8 + Ribbon->Phase + Turn[i] * 2) * 3 / 8;
            Gain = Gain * FadeIn / INBV_SCENE_ONE;

            for (Part = 0; Part < 3; Part++)
            {
                LONG Color = InbvSceneColors[Index][Part] * (INBV_SCENE_ONE - Tone) +
                             InbvSceneColors[Index + 1][Part] * Tone;

                Column->Color[i][Part] = (USHORT)((LONGLONG)(Color / 256) * Gain / INBV_SCENE_ONE);
            }
        }
    }
}

static VOID
InbvGopSceneBackdrop(
    _In_ ULONG x,
    _In_ ULONG y,
    _Out_writes_(3) PULONG Color)
{
    BOOT_BACKDROP_ROW Row;

    if (!g_Backdrop.Active)
    {
        Color[0] = Color[1] = Color[2] = 0;
        return;
    }
    BootBackdropRow(y, g_Backdrop.Height, &Row);
    BootBackdropShade(&Row, x, g_Backdrop.Width, Color);
}

static VOID
InbvGopSceneShade(
    _In_ ULONG x,
    _In_ LONG y,
    _In_ ULONG Fade,
    _Inout_updates_(3) PULONG Color)
{
    const INBV_LOGO_STATE *S = &g_Logo;
    const INBV_SCENE_COLUMN *Column;
    ULONG Light[3] = { 0, 0, 0 };
    ULONG i, Part;

    if (S->Ribbons == 0)
        return;

    Column = &S->Columns[x];
    for (i = 0; i < S->Ribbons; i++)
    {
        LONG Depth = y * 256 - Column->Curve[i] + 256;
        ULONG Index, Amount;

        if (Depth <= 0)
            continue;
        Index = (ULONG)Depth / 256;
        if (Index >= S->DecayEnd)
            continue;
        Depth &= 255;
        Amount = (S->Decay[Index] * (256 - (ULONG)Depth) + S->Decay[Index + 1] * (ULONG)Depth) / 256;
        Light[0] += Amount * Column->Color[i][0];
        Light[1] += Amount * Column->Color[i][1];
        Light[2] += Amount * Column->Color[i][2];
    }

    for (Part = 0; Part < 3; Part++)
    {
        ULONG Added = min((Light[Part] / 256) * Fade / 256, INBV_SCENE_PIXEL_MAX);

        ASSERT(Color[Part] <= INBV_SCENE_PIXEL_MAX);
        Color[Part] += Added * (INBV_SCENE_PIXEL_MAX - Color[Part]) / INBV_SCENE_PIXEL_MAX;
    }
}

static ULONG
InbvGopScenePixel(
    _In_reads_(3) const ULONG *Color,
    _In_ ULONG x,
    _In_ ULONG y)
{
    return g_Backdrop.Channel[0][BootBackdropByte(Color[0], x, y)] |
           g_Backdrop.Channel[1][BootBackdropByte(Color[1], x, y)] |
           g_Backdrop.Channel[2][BootBackdropByte(Color[2], x, y)];
}

static VOID
InbvGopSceneRenderRow(
    _In_ ULONG y,
    _In_ ULONG Fade)
{
    const INBV_LOGO_STATE *S = &g_Logo;
    PULONG Row = S->Frame + (SIZE_T)y * S->Width;
    BOOT_BACKDROP_ROW Backdrop;
    ULONG x, i;

    if (g_Backdrop.Active)
        BootBackdropRow(S->Top + y, g_Backdrop.Height, &Backdrop);

    for (x = 0; x < S->Width; x += S->Step)
    {
        ULONG Color[3] = { 0, 0, 0 }, Pixel;

        if (g_Backdrop.Active)
            BootBackdropShade(&Backdrop, S->Left + x, g_Backdrop.Width, Color);
        InbvGopSceneShade(x, (LONG)y, Fade, Color);
        Pixel = InbvGopScenePixel(Color, (S->Left + x) / S->Step, (S->Top + y) / S->Step);
        for (i = x; i < min(x + S->Step, S->Width); i++)
            Row[i] = Pixel;
    }
}

static VOID
InbvGopSceneRender(
    _In_ const INBV_LOGO_LIGHT *Light)
{
    static const UCHAR Tint[3] = { 228, 236, 255 };
    const INBV_LOGO_STATE *S = &g_Logo;
    const LONG Lens = (LONG)S->MarkHeight / 7;
    ULONG x, y, Part, Fade;

    ASSERT(S->Step != 0);

    for (y = 0; y < S->Height; y++)
    {
        if (y % S->Step != 0)
        {
            RtlCopyMemory(S->Frame + (SIZE_T)y * S->Width,
                          S->Frame + (SIZE_T)(y - 1) * S->Width,
                          S->Width * sizeof(ULONG));
            continue;
        }
        Fade = min(y, S->Height - 1 - y) * INBV_SCENE_TURN / S->Height;
        Fade = (ULONG)InbvGopSceneSmooth((LONG)Fade * 14) / 16;
        InbvGopSceneRenderRow(y, Fade);
    }

    for (y = 0; y < S->MarkHeight; y++)
    {
        PULONG Row = S->Frame + (SIZE_T)(S->MarkTop + y) * S->Width + S->MarkLeft;

        for (x = 0; x < S->MarkWidth; x++)
        {
            SIZE_T Index = (SIZE_T)y * S->MarkWidth + x;
            ULONG Color[3], Glass[3], Mask = S->Mask[Index], Lit, Rim = S->Rim[Index];
            ULONG FrameX = S->MarkLeft + x, FrameY = S->MarkTop + y;

            if (Mask == 0)
                continue;

            Lit = InbvGopLogoLit(Light, (LONG)x, (LONG)y);
            InbvGopSceneBackdrop(S->Left + FrameX, S->Top + FrameY, Color);
            RtlCopyMemory(Glass, Color, sizeof(Glass));
            if (Mask != 255)
                InbvGopSceneShade(FrameX, (LONG)FrameY, 256, Color);
            InbvGopSceneShade(min(FrameX + (ULONG)Lens, S->Width - 1), (LONG)FrameY - Lens, 256, Glass);
            for (Part = 0; Part < 3; Part++)
            {
                ULONG Value = Glass[Part] * 3 / 4 + Tint[Part] * 16 * 5 / 32;
                ULONG Bright = Tint[Part] * 16 * 7 / 8 + Glass[Part] / 8;

                Value = (Value * (255 - Lit) + Bright * Lit) / 255;
                Value += (INBV_SCENE_PIXEL_MAX - min(Value, INBV_SCENE_PIXEL_MAX)) * Rim / 255;
                Color[Part] = (Color[Part] * (255 - Mask) + min(Value, INBV_SCENE_PIXEL_MAX) * Mask) / 255;
            }
            Row[x] = InbvGopScenePixel(Color, S->Left + FrameX, S->Top + FrameY);
        }
    }
}

static VOID NTAPI
InbvGopLogoThread(PVOID Context)
{
    const INBV_LOGO_STATE *S = &g_Logo;
    LARGE_INTEGER Delay;
    INBV_LOGO_LIGHT Light;
    ULONGLONG Now, Last, Next, Begin, LoopStart = 0;
    ULONG Shown = 0, Target;

    UNREFERENCED_PARAMETER(Context);
    ASSERT(S->Frame != NULL);
    ASSERT(S->MarkLeft + S->MarkWidth <= S->Width);
    ASSERT(S->MarkTop + S->MarkHeight <= S->Height);
    Begin = Last = Next = KeQueryInterruptTime();

    for (;;)
    {
        Now = KeQueryInterruptTime();
        if (Shown < INBV_LOGO_PROGRESS_MAX)
        {
            Target = (ULONG)ReadNoFence(&g_LogoTarget);
            if (Shown < Target)
            {
                Shown = (ULONG)min((ULONGLONG)Target,
                                   Shown + (Now - Last) * INBV_LOGO_PROGRESS_RATE / 10000000);
            }
            InbvGopLogoFill(Shown, &Light);
            LoopStart = Now;
        }
        else
        {
            InbvGopLogoSweep(Now - LoopStart, &Light);
        }

        InbvGopSceneAdvance((ULONG)((Now - Begin) / 10000));
        InbvGopSceneRender(&Light);
        if (!InbvGopLogoBlit())
            break;

        Last = Now;
        Now = KeQueryInterruptTime();
        Next = max(Next + S->FrameInterval, Now + (Now - Last) * INBV_SCENE_IDLE_SHARE);
        if (Next <= Now)
            Next = Now + S->FrameInterval;
        Delay.QuadPart = (LONGLONG)(Now - Next);
        if (KeWaitForSingleObject(&g_LogoStop,
                                  Executive,
                                  KernelMode,
                                  FALSE,
                                  &Delay) != STATUS_TIMEOUT)
        {
            break;
        }
    }

    InbvGopLogoFill(INBV_LOGO_PROGRESS_MAX, &Light);
    InbvGopSceneRender(&Light);
    InbvGopLogoBlit();

    InbvGopLogoResetState();
    KeSetEvent(&g_LogoDone, IO_NO_INCREMENT, FALSE);
    PsTerminateSystemThread(STATUS_SUCCESS);
}

CODE_SEG("INIT")
static VOID
InbvGopBackdropSetup(
    _In_ const LOADER_PARAMETER_FRAMEBUFFER *FbInfo,
    _In_ ULONG ScreenWidth,
    _In_ ULONG ScreenHeight)
{
    const ULONG Masks[3] = { FbInfo->RedMask, FbInfo->GreenMask, FbInfo->BlueMask };
    ULONG Part, i;

    ASSERT(ScreenWidth != 0 && ScreenHeight != 0);

    for (Part = 0; Part < 3; Part++)
    {
        ULONG Shift = InbvMaskShift(Masks[Part]);
        ULONG Max = InbvMaskMax(Masks[Part] >> Shift);

        for (i = 0; i < RTL_NUMBER_OF(g_Backdrop.Channel[Part]); i++)
            g_Backdrop.Channel[Part][i] = (((i * Max + 127) / 255) << Shift) & Masks[Part];
    }
    g_Backdrop.Width = ScreenWidth;
    g_Backdrop.Height = ScreenHeight;
    g_Backdrop.Active = !InbvQueryBgrtInfo(NULL);
}

CODE_SEG("INIT")
static BOOLEAN
InbvGopLogoShape(
    _In_ ULONG Width)
{
    INBV_LOGO_STATE *S = &g_Logo;

    S->MarkWidth = Width;
    S->MarkHeight = BootMarkHeight(Width);

    return S->MarkWidth != 0 && S->MarkHeight != 0;
}

CODE_SEG("INIT")
static VOID
InbvGopScenePlace(
    _In_ ULONG ScreenWidth,
    _In_ ULONG ScreenHeight,
    _In_ ULONG Dpi)
{
    INBV_LOGO_STATE *S = &g_Logo;
    INBV_GOP_RECT Wordmark;
    ULONG Center = ScreenHeight / 2, Above = 0, Below = ScreenHeight, Half;
    ULONG SmallWidth = S->MarkWidth;

    if (!g_Backdrop.Active)
        return;

    if (InbvGopComputeWordmarkRect(ScreenWidth, ScreenHeight, Dpi, &Wordmark))
        Above = Wordmark.Y + Wordmark.Height;
    if (g_Status.Ready)
        Below = g_Status.PixelTop;
    if (Above >= Center || Below <= Center)
        return;

    Half = min(min(Center - Above, Below - Center), InbvGopScaleForDpi(INBV_SCENE_HEIGHT, Dpi) / 2);
    Half = min(Half, INBV_SCENE_AREA / 2 / ScreenWidth);
    if (!InbvGopLogoShape(InbvGopScaleForDpi(INBV_SCENE_MARK_WIDTH, Dpi)) ||
        S->MarkWidth > ScreenWidth ||
        S->MarkHeight > Half)
    {
        InbvGopLogoShape(SmallWidth);
        return;
    }

    S->Width = ScreenWidth;
    S->Height = Half * 2;
    S->Left = 0;
    S->Top = Center - Half;
    S->MarkLeft = (S->Width - S->MarkWidth) / 2;
    S->MarkTop = (S->Height - S->MarkHeight) / 2;
    S->Ribbons = INBV_SCENE_RIBBONS;
    while ((ULONGLONG)S->Width * S->Height / (S->Step * S->Step) > INBV_SCENE_SAMPLES)
        S->Step++;
}

CODE_SEG("INIT")
static BOOLEAN
InbvGopSceneAllocate(VOID)
{
    INBV_LOGO_STATE *S = &g_Logo;
    const SIZE_T MarkSize = (SIZE_T)S->MarkWidth * S->MarkHeight;
    const ULONG Offset = max(S->MarkWidth / 50, 1UL);
    ULONG Level = 160 * 65536, x, y, i;

    S->Frame = ExAllocatePoolWithTag(NonPagedPool,
                                     (SIZE_T)S->Width * S->Height * sizeof(ULONG),
                                     INBV_LOGO_POOL_TAG);
    S->Mask = ExAllocatePoolWithTag(NonPagedPool, MarkSize * 2, INBV_LOGO_POOL_TAG);
    if (!S->Frame || !S->Mask)
        return FALSE;
    S->Rim = S->Mask + MarkSize;

    for (y = 0; y < S->MarkHeight; y++)
    {
        for (x = 0; x < S->MarkWidth; x++)
            S->Mask[(SIZE_T)y * S->MarkWidth + x] = (UCHAR)BootMarkCoverage(S->MarkWidth, (LONG)x, (LONG)y);
    }

    for (y = 0; y < S->MarkHeight; y++)
    {
        for (x = 0; x < S->MarkWidth; x++)
        {
            SIZE_T Index = (SIZE_T)y * S->MarkWidth + x;
            ULONG Cover = S->Mask[Index], Lit = 0, Dim = 0;

            if (x >= Offset && y >= Offset)
                Lit = S->Mask[Index - (SIZE_T)Offset * S->MarkWidth - Offset];
            if (x + Offset < S->MarkWidth && y + Offset < S->MarkHeight)
                Dim = S->Mask[Index + (SIZE_T)Offset * S->MarkWidth + Offset];

            S->Rim[Index] = (UCHAR)max((Cover - min(Lit, Cover)) * 5 / 8, (Cover - min(Dim, Cover)) / 4);
        }
    }

    if (S->Ribbons == 0)
        return TRUE;

    S->Columns = ExAllocatePoolWithTag(NonPagedPool,
                                       (SIZE_T)S->Width * sizeof(*S->Columns),
                                       INBV_LOGO_POOL_TAG);
    S->Decay = ExAllocatePoolWithTag(NonPagedPool,
                                     ((SIZE_T)S->Height + 1) * sizeof(*S->Decay),
                                     INBV_LOGO_POOL_TAG);
    if (!S->Columns || !S->Decay)
        return FALSE;

    S->Decay[0] = 0;
    for (i = 1; i <= S->Height; i++)
    {
        S->Decay[i] = (USHORT)(Level / 65536);
        if (i <= 2)
            S->Decay[i] = 256;
        Level -= Level / max(S->Height / 6, 2UL);
    }
    S->DecayEnd = S->Height;
    return TRUE;
}

CODE_SEG("INIT")
static BOOLEAN
InbvGopLogoSetup(
    _In_ ULONG ScreenWidth,
    _In_ ULONG ScreenHeight)
{
    INBV_LOGO_STATE *S = &g_Logo;
    LOADER_PARAMETER_FRAMEBUFFER FbInfo;
    ULONG RedShift, GreenShift, BlueShift;
    ULONG RedMax, GreenMax, BlueMax;
    ULONG HalfHeight, CenterY, TopHalf, Lift, i, Root;
    ULONG Increment, Frame100ns;

    RtlZeroMemory(S, sizeof(*S));

    if (!InbvGopQueryInfo(&FbInfo))
        return FALSE;

    if (!InbvGopLogoShape(InbvGopScaleForDpi(INBV_LOGO_WIDTH, FbInfo.Dpi)))
        return FALSE;

    S->Width = S->MarkWidth;
    S->Height = S->MarkHeight;
    S->Step = 1;
    if (S->Width > ScreenWidth ||
        S->Height > ScreenHeight)
    {
        return FALSE;
    }

    S->Left = (ScreenWidth - S->Width) / 2;

    HalfHeight = ScreenHeight / 2;
    CenterY = (ULONG)(HalfHeight +
                      (ScreenHeight - HalfHeight) * INBV_CENTERMARK_VPOS);
    TopHalf = (ULONG)(((ULONGLONG)S->Height * INBV_LOGO_TOP_WIDTH) / (2 * INBV_LOGO_WIDTH));
    Lift = InbvGopScaleForDpi(INBV_LOGO_LIFT, FbInfo.Dpi);
    S->Top = (CenterY > TopHalf + Lift) ? (CenterY - TopHalf - Lift) : 0;
    if (S->Top + S->Height > ScreenHeight)
        S->Top = ScreenHeight - S->Height;

    {
        VID_DISPLAY_INFO DisplayInfo;
        ULONG LogoBottom;

        InbvQueryDisplayInfo(&DisplayInfo);
        if (DisplayInfo.PhysicalHeight && DisplayInfo.Height && DisplayInfo.Width &&
            DisplayInfo.CharacterWidth && DisplayInfo.CharacterHeight < DisplayInfo.Height)
        {
            LogoBottom = (ULONG)(((ULONGLONG)(S->Top + S->Height) * DisplayInfo.Height) /
                                 DisplayInfo.PhysicalHeight);
            g_Status.Width = DisplayInfo.Width;
            g_Status.CharWidth = DisplayInfo.CharacterWidth;
            g_Status.Height = DisplayInfo.CharacterHeight;
            g_Status.Top = (LogoBottom + DisplayInfo.Height) / 2 - DisplayInfo.CharacterHeight / 2;
            if (g_Status.Top + g_Status.Height > DisplayInfo.Height)
                g_Status.Top = DisplayInfo.Height - g_Status.Height;
            g_Status.PixelTop = (ULONG)(((ULONGLONG)g_Status.Top * DisplayInfo.PhysicalHeight) /
                                        DisplayInfo.Height);
            g_Status.PixelHeight = (ULONG)(((ULONGLONG)g_Status.Height * DisplayInfo.PhysicalHeight) /
                                           DisplayInfo.Height);
            g_Status.PixelWidth = DisplayInfo.PhysicalWidth;
            if (g_Status.PixelWidth && g_Status.PixelHeight)
            {
                g_Status.Coverage = ExAllocatePoolWithTag(NonPagedPool,
                                                          (SIZE_T)g_Status.PixelWidth *
                                                          g_Status.PixelHeight,
                                                          INBV_LOGO_POOL_TAG);
                g_Status.Row = ExAllocatePoolWithTag(NonPagedPool,
                                                     (SIZE_T)g_Status.PixelWidth * sizeof(ULONG),
                                                     INBV_LOGO_POOL_TAG);
                if (!g_Status.Coverage || !g_Status.Row)
                    InbvGopStatusFree(g_Status.Coverage, g_Status.Row);
            }
            g_Status.Ready = TRUE;
        }
    }

    InbvGopScenePlace(ScreenWidth, ScreenHeight, FbInfo.Dpi);

    RedShift   = InbvMaskShift(FbInfo.RedMask);
    GreenShift = InbvMaskShift(FbInfo.GreenMask);
    BlueShift  = InbvMaskShift(FbInfo.BlueMask);
    RedMax     = InbvMaskMax(FbInfo.RedMask   >> RedShift);
    GreenMax   = InbvMaskMax(FbInfo.GreenMask >> GreenShift);
    BlueMax    = InbvMaskMax(FbInfo.BlueMask  >> BlueShift);

    for (i = 0; i < RTL_NUMBER_OF(g_Status.Lut); ++i)
    {
        for (Root = 0; (Root + 1) * (Root + 1) <= i * 255; Root++);
        if (i * 255 - Root * Root > Root)
            Root++;
        g_Status.Lut[i] = InbvPackColor(FbInfo.RedMask, FbInfo.GreenMask, FbInfo.BlueMask,
                                        RedShift, GreenShift, BlueShift,
                                        RedMax, GreenMax, BlueMax,
                                        (UCHAR)(INBV_LOGO_RED * Root / 255),
                                        (UCHAR)(INBV_LOGO_GREEN * Root / 255),
                                        (UCHAR)(INBV_LOGO_BLUE * Root / 255));
    }

    Increment = KeQueryTimeIncrement();
    if (Increment == 0)
        Increment = INBV_LOGO_DEFAULT_INCREMENT;

    Frame100ns = (ULONG)INBV_LOGO_FRAME_MS * 10000;
    Frame100ns = ((Frame100ns + Increment - 1) / Increment) * Increment;
    if (Frame100ns == 0)
        Frame100ns = Increment;

    S->FrameInterval = Frame100ns;

    return InbvGopSceneAllocate();
}

CODE_SEG("INIT")
static VOID
InbvGopLogoStart(
    _In_ ULONG ScreenWidth,
    _In_ ULONG ScreenHeight)
{
    HANDLE Thread;
    OBJECT_ATTRIBUTES ObjAttr;

    if (g_LogoReady)
        return;

    if (!InbvGopLogoSetup(ScreenWidth, ScreenHeight))
    {
        InbvGopLogoResetState();
        return;
    }

    KeInitializeEvent(&g_LogoStop, NotificationEvent, FALSE);
    KeInitializeEvent(&g_LogoDone, NotificationEvent, FALSE);
    g_LogoReady = TRUE;

    InitializeObjectAttributes(&ObjAttr, NULL, OBJ_KERNEL_HANDLE, NULL, NULL);
    if (NT_SUCCESS(PsCreateSystemThread(&Thread, 0, &ObjAttr, NULL, NULL,
                                        InbvGopLogoThread, NULL)))
    {
        ZwClose(Thread);
    }
    else
    {
        InbvGopLogoResetState();
        g_LogoReady = FALSE;
    }
}

VOID
NTAPI
InbvIndicateProgress(VOID)
{
    LONG Old, New;

    do
    {
        Old = ReadNoFence(&g_LogoTarget);
        New = Old + (INBV_LOGO_PROGRESS_CEILING - Old) / INBV_LOGO_PROGRESS_SHARE;
        if (New <= Old)
            return;
    } while (InterlockedCompareExchange(&g_LogoTarget, New, Old) != Old);
}

VOID
NTAPI
InbvGopLogoComplete(VOID)
{
    InterlockedExchange(&g_LogoTarget, INBV_LOGO_PROGRESS_MAX);
}

VOID
NTAPI
InbvGopLogoStop(VOID)
{
    if (!g_LogoReady)
        return;

    KeSetEvent(&g_LogoStop, IO_NO_INCREMENT, FALSE);
    KeWaitForSingleObject(&g_LogoDone, Executive, KernelMode, FALSE, NULL);
    g_LogoReady = FALSE;
}

static VOID
InbvGopStatusRow(
    _In_reads_(g_Status.PixelWidth) const UCHAR *Coverage,
    _In_ ULONG y)
{
    static const UCHAR Text[3] = { INBV_LOGO_RED, INBV_LOGO_GREEN, INBV_LOGO_BLUE };
    BOOT_BACKDROP_ROW Row;
    ULONG Color[3], x, Part;

    if (!g_Backdrop.Active)
    {
        for (x = 0; x < g_Status.PixelWidth; x++)
            g_Status.Row[x] = g_Status.Lut[Coverage[x]];
        return;
    }

    BootBackdropRow(y, g_Backdrop.Height, &Row);
    for (x = 0; x < g_Status.PixelWidth; x++)
    {
        BootBackdropShade(&Row, x, g_Backdrop.Width, Color);
        for (Part = 0; Part < 3; Part++)
            Color[Part] = (Color[Part] * (255 - Coverage[x]) + Text[Part] * 16 * Coverage[x]) / 255;
        g_Status.Row[x] = InbvGopScenePixel(Color, x, y);
    }
}

BOOLEAN
NTAPI
InbvGopDisplayStatus(
    _In_ PCSTR String)
{
    CHAR Line[128];
    SIZE_T Start, End, Length, MaxChars;
    ULONG Left, y;

    if (!g_Status.Ready)
        return FALSE;

    End = strlen(String);
    while (End != 0 && (String[End - 1] == '\r' || String[End - 1] == '\n' || String[End - 1] == ' '))
        End--;
    Start = End;
    while (Start != 0 && String[Start - 1] != '\r' && String[Start - 1] != '\n')
        Start--;
    while (Start < End && String[Start] == ' ')
        Start++;

    MaxChars = g_Status.Width / g_Status.CharWidth;
    MaxChars = (MaxChars > 2) ? (MaxChars - 2) : 0;
    if (MaxChars >= sizeof(Line))
        MaxChars = sizeof(Line) - 1;
    Length = End - Start;
    if (Length > MaxChars)
        Length = MaxChars;
    if (Length == 0)
        return TRUE;
    RtlCopyMemory(Line, String + Start, Length);
    Line[Length] = '\0';

    InbvAcquireLock();
    if (g_Status.Ready &&
        InbvIsBootDriverInstalled() &&
        InbvGetDisplayState() == INBV_DISPLAY_STATE_OWNED)
    {
        if (g_Status.Coverage &&
            VidRenderStatusText(Line, g_Status.Coverage, g_Status.PixelWidth, g_Status.PixelHeight))
        {
            for (y = 0; y < g_Status.PixelHeight; y++)
            {
                const UCHAR *Source = g_Status.Coverage + (SIZE_T)y * g_Status.PixelWidth;

                InbvGopStatusRow(Source, g_Status.PixelTop + y);
                VidBufferToScreenBlt((PUCHAR)g_Status.Row,
                                     0,
                                     g_Status.PixelTop + y,
                                     g_Status.PixelWidth,
                                     1,
                                     g_Status.PixelWidth * sizeof(ULONG));
            }
        }
        else
        {
            InbvGopFillStatusBand();
            Left = (g_Status.Width - (ULONG)Length * g_Status.CharWidth + g_Status.CharWidth) /
                   (2 * g_Status.CharWidth) * g_Status.CharWidth;
            VidSetScrollRegion(Left,
                               g_Status.Top,
                               min(Left + ((ULONG)Length + 1) * g_Status.CharWidth, g_Status.Width) - 1,
                               g_Status.Top + g_Status.Height - 1);
            VidDisplayString(Line);
        }
    }
    InbvReleaseLock();
    return TRUE;
}

VOID
NTAPI
InbvGopEraseStatus(VOID)
{
    if (!g_Status.Ready)
        return;

    InbvAcquireLock();
    if (g_Status.Ready &&
        InbvIsBootDriverInstalled() &&
        InbvGetDisplayState() == INBV_DISPLAY_STATE_OWNED)
    {
        InbvGopFillStatusBand();
    }
    InbvReleaseLock();
}

VOID
NTAPI
InbvGopClearStatus(VOID)
{
    PUCHAR Coverage;
    PULONG Row;

    if (!g_Status.Ready)
        return;

    InbvAcquireLock();
    if (InbvIsBootDriverInstalled() && InbvGetDisplayState() == INBV_DISPLAY_STATE_OWNED)
        InbvGopFillStatusBand();
    g_Status.Ready = FALSE;
    Coverage = g_Status.Coverage;
    Row = g_Status.Row;
    InbvReleaseLock();

    InbvGopStatusFree(Coverage, Row);
}

static VOID
NTAPI
InbvGopDisplayFilter(
    _Inout_ PCSTR *String)
{
    InbvGopDisplayStatus(*String);
    *String = "";
}

typedef struct _INBV_GOP_RGB
{
    ULONG Red;
    ULONG Green;
    ULONG Blue;
    ULONG Alpha;
} INBV_GOP_RGB, *PINBV_GOP_RGB;

static UCHAR
InbvGopExtractChannel(ULONG Pixel, ULONG Mask)
{
    ULONG Shift;
    ULONG MaxValue;
    ULONG Value;

    if (!Mask)
        return 0;

    Shift = InbvMaskShift(Mask);
    MaxValue = InbvMaskMax(Mask >> Shift);
    if (!MaxValue)
        return 0;

    Value = (Pixel & Mask) >> Shift;
    return (UCHAR)(((ULONGLONG)Value * 255 + MaxValue / 2) / MaxValue);
}

static PULONG InbvBootScreen;
static ULONG InbvBootScreenWidth;
static ULONG InbvBootScreenHeight;
static EX_PUSH_LOCK InbvBootScreenLock;

static
PULONG
InbvTakeBootScreen(VOID)
{
    PULONG Pixels;

    KeEnterCriticalRegion();
    ExAcquirePushLockExclusive(&InbvBootScreenLock);
    Pixels = InterlockedExchangePointer((PVOID *)&InbvBootScreen, NULL);
    ExReleasePushLockExclusive(&InbvBootScreenLock);
    KeLeaveCriticalRegion();
    return Pixels;
}

static
BOOLEAN
InbvGopScreenReadable(
    _Out_ PLOADER_PARAMETER_FRAMEBUFFER FbInfo,
    _Out_ PVID_DISPLAY_INFO DisplayInfo)
{
    if (KeGetCurrentIrql() != PASSIVE_LEVEL ||
        !InbvIsBootDriverInstalled() ||
        InbvGetDisplayState() != INBV_DISPLAY_STATE_OWNED ||
        !InbvGetGopFrameBufferInfo(FbInfo) ||
        !FbInfo->RedMask || !FbInfo->GreenMask || !FbInfo->BlueMask)
    {
        return FALSE;
    }

    InbvQueryDisplayInfo(DisplayInfo);
    return DisplayInfo->PhysicalWidth && DisplayInfo->PhysicalHeight &&
           DisplayInfo->PhysicalWidth <= MAXULONG / sizeof(ULONG) / DisplayInfo->PhysicalHeight;
}

BOOLEAN
NTAPI
InbvGopCaptureScreen(VOID)
{
    LOADER_PARAMETER_FRAMEBUFFER FbInfo;
    VID_DISPLAY_INFO DisplayInfo;
    PULONG Pixels;
    SIZE_T Count, i;

    if (InbvBootScreen)
        return TRUE;
    if (!InbvGopScreenReadable(&FbInfo, &DisplayInfo))
        return FALSE;

    Count = (SIZE_T)DisplayInfo.PhysicalWidth * DisplayInfo.PhysicalHeight;
    Pixels = ExAllocatePoolWithTag(PagedPool, Count * sizeof(ULONG), INBV_LOGO_POOL_TAG);
    if (!Pixels)
        return FALSE;

    VidScreenToBufferBlt((PUCHAR)Pixels,
                         0,
                         0,
                         DisplayInfo.PhysicalWidth,
                         DisplayInfo.PhysicalHeight,
                         DisplayInfo.PhysicalWidth * sizeof(ULONG));

    if (FbInfo.RedMask == 0x00FF0000 && FbInfo.GreenMask == 0x0000FF00 && FbInfo.BlueMask == 0x000000FF)
    {
        for (i = 0; i < Count; i++)
            Pixels[i] &= 0x00FFFFFF;
    }
    else
    {
        for (i = 0; i < Count; i++)
        {
            ULONG Pixel = Pixels[i];

            Pixels[i] = ((ULONG)InbvGopExtractChannel(Pixel, FbInfo.RedMask) << 16) |
                        ((ULONG)InbvGopExtractChannel(Pixel, FbInfo.GreenMask) << 8) |
                        (ULONG)InbvGopExtractChannel(Pixel, FbInfo.BlueMask);
        }
    }

    InbvBootScreenWidth = DisplayInfo.PhysicalWidth;
    InbvBootScreenHeight = DisplayInfo.PhysicalHeight;
    KeEnterCriticalRegion();
    ExAcquirePushLockExclusive(&InbvBootScreenLock);
    InterlockedExchangePointer((PVOID *)&InbvBootScreen, Pixels);
    ExReleasePushLockExclusive(&InbvBootScreenLock);
    KeLeaveCriticalRegion();
    return TRUE;
}

NTSTATUS
NTAPI
InbvQueryBootScreen(
    _Out_writes_bytes_opt_(*Height * Stride) PVOID Bits,
    _In_ LONG Stride,
    _Inout_ PULONG Width,
    _Inout_ PULONG Height)
{
    LOADER_PARAMETER_FRAMEBUFFER FbInfo;
    VID_DISPLAY_INFO DisplayInfo;
    PULONG Pixels;
    ULONG y;

    if (!Width || !Height)
        return STATUS_INVALID_PARAMETER;

    if (!Bits)
    {
        if (InbvBootScreen)
        {
            *Width = InbvBootScreenWidth;
            *Height = InbvBootScreenHeight;
        }
        else if (InbvGopScreenReadable(&FbInfo, &DisplayInfo))
        {
            *Width = DisplayInfo.PhysicalWidth;
            *Height = DisplayInfo.PhysicalHeight;
        }
        else
        {
            return STATUS_NOT_FOUND;
        }
        return STATUS_BUFFER_TOO_SMALL;
    }

    if (!InbvGopCaptureScreen())
        return STATUS_NOT_FOUND;

    if (*Width != InbvBootScreenWidth ||
        *Height != InbvBootScreenHeight ||
        (ULONG)((Stride < 0) ? -Stride : Stride) < InbvBootScreenWidth * sizeof(ULONG))
    {
        return STATUS_INVALID_PARAMETER;
    }

    Pixels = InbvTakeBootScreen();
    if (!Pixels)
        return STATUS_NOT_FOUND;

    for (y = 0; y < InbvBootScreenHeight; y++)
    {
        RtlCopyMemory((PUCHAR)Bits + (LONG_PTR)y * Stride,
                      Pixels + (SIZE_T)y * InbvBootScreenWidth,
                      InbvBootScreenWidth * sizeof(ULONG));
    }
    ExFreePoolWithTag(Pixels, INBV_LOGO_POOL_TAG);
    return STATUS_SUCCESS;
}

VOID
NTAPI
InbvDiscardBootScreen(VOID)
{
    PVOID Pixels = InbvTakeBootScreen();

    if (Pixels)
        ExFreePoolWithTag(Pixels, INBV_LOGO_POOL_TAG);
}

NTSTATUS
NTAPI
InbvCopyBootScreen(
    _Out_writes_bytes_(Height * Stride) PVOID Bits,
    _In_ LONG Stride,
    _In_ ULONG Width,
    _In_ ULONG Height)
{
    NTSTATUS Status = STATUS_NOT_FOUND;
    ULONG y;

    if (!Bits)
        return STATUS_INVALID_PARAMETER;

    KeEnterCriticalRegion();
    ExAcquirePushLockShared(&InbvBootScreenLock);
    if (InbvBootScreen)
    {
        if (Width != InbvBootScreenWidth ||
            Height != InbvBootScreenHeight ||
            (ULONG)((Stride < 0) ? -Stride : Stride) < InbvBootScreenWidth * sizeof(ULONG))
        {
            Status = STATUS_INVALID_PARAMETER;
        }
        else
        {
            for (y = 0; y < InbvBootScreenHeight; y++)
            {
                RtlCopyMemory((PUCHAR)Bits + (LONG_PTR)y * Stride,
                              InbvBootScreen + (SIZE_T)y * InbvBootScreenWidth,
                              InbvBootScreenWidth * sizeof(ULONG));
            }
            Status = STATUS_SUCCESS;
        }
    }
    ExReleasePushLockShared(&InbvBootScreenLock);
    KeLeaveCriticalRegion();
    return Status;
}

static VOID
InbvGopReadWordmarkPixel(
    _In_reads_bytes_(Stride * SrcHeight) const UCHAR *Bits,
    ULONG Stride,
    ULONG BitCount,
    BOOLEAN TopDown,
    ULONG SrcHeight,
    ULONG X,
    ULONG Y,
    _In_reads_opt_(PaletteCount) const RGBQUAD *Palette,
    ULONG PaletteCount,
    ULONG RedMask,
    ULONG GreenMask,
    ULONG BlueMask,
    ULONG AlphaMask,
    _Out_ PINBV_GOP_RGB Color)
{
    const UCHAR *Row;

    Row = Bits + (SIZE_T)(TopDown ? Y : (SrcHeight - 1 - Y)) * Stride;
    if (BitCount == 4)
    {
        UCHAR Value = Row[X / 2];
        ULONG Index = (X & 1) ? (Value & 0x0f) : (Value >> 4);

        if (Index >= PaletteCount)
            Index = 0;

        Color->Red = Palette[Index].rgbRed;
        Color->Green = Palette[Index].rgbGreen;
        Color->Blue = Palette[Index].rgbBlue;
        Color->Alpha = 255;
    }
    else
    {
        ULONG Pixel;
        ULONG Alpha = 255;

        RtlCopyMemory(&Pixel, Row + (SIZE_T)X * sizeof(Pixel), sizeof(Pixel));
        Color->Red = InbvGopExtractChannel(Pixel, RedMask);
        Color->Green = InbvGopExtractChannel(Pixel, GreenMask);
        Color->Blue = InbvGopExtractChannel(Pixel, BlueMask);

        if (AlphaMask)
            Alpha = InbvGopExtractChannel(Pixel, AlphaMask);

        Color->Red = (Color->Red * Alpha + 127) / 255;
        Color->Green = (Color->Green * Alpha + 127) / 255;
        Color->Blue = (Color->Blue * Alpha + 127) / 255;
        Color->Alpha = Alpha;
    }
}

static
BOOLEAN
InbvGopDrawWordmark(
    _In_ ULONG ScreenWidth,
    _In_ ULONG ScreenHeight,
    _In_opt_ const INBV_GOP_RECT *WordmarkRectOverride)
{
    PUCHAR Bitmap;
    PBITMAPINFOHEADER Header;
    ULONG SrcWidth, SrcHeight, SrcDelta;
    INBV_GOP_RECT WordmarkRect;
    ULONG DstWidth, DstHeight, DestX, DestY;
    BOOLEAN TopDown = FALSE;
    PUCHAR Bits;
    LPRGBQUAD Palette = NULL;
    ULONG PaletteCount = 0;
    ULONG SourceRedMask = 0x00ff0000;
    ULONG SourceGreenMask = 0x0000ff00;
    ULONG SourceBlueMask = 0x000000ff;
    ULONG SourceAlphaMask = 0;

    LOADER_PARAMETER_FRAMEBUFFER FbInfo;
    ULONG RedMask = 0, GreenMask = 0, BlueMask = 0;
    ULONG RedShift = 0, GreenShift = 0, BlueShift = 0;
    ULONG RedMax = 0, GreenMax = 0, BlueMax = 0;

    Bitmap = InbvGetResourceAddress(IDB_GOP_LOGO);
    Header = (PBITMAPINFOHEADER)Bitmap;
    if (!InbvGopValidateWordmarkHeader(Header))
        return FALSE;

    SrcWidth = (ULONG)Header->biWidth;
    SrcHeight = (Header->biHeight < 0) ? (ULONG)(-Header->biHeight) : (ULONG)Header->biHeight;
    TopDown = (Header->biHeight < 0);
    if (!SrcWidth || !SrcHeight)
        return FALSE;

    if (!InbvGopQueryInfo(&FbInfo))
        return FALSE;

    if (WordmarkRectOverride)
    {
        WordmarkRect = *WordmarkRectOverride;
    }
    else
    {
        if (!InbvGopComputeWordmarkRect(ScreenWidth, ScreenHeight, FbInfo.Dpi, &WordmarkRect))
            return FALSE;
    }

    DstWidth = WordmarkRect.Width;
    DstHeight = WordmarkRect.Height;
    DestX = WordmarkRect.X;
    DestY = WordmarkRect.Y;

    if (!DstWidth || !DstHeight || DestX >= ScreenWidth || DestY >= ScreenHeight)
    {
        return FALSE;
    }

    DstWidth = min(DstWidth, ScreenWidth - DestX);
    DstHeight = min(DstHeight, ScreenHeight - DestY);

    RedMask = FbInfo.RedMask; GreenMask = FbInfo.GreenMask; BlueMask = FbInfo.BlueMask;
    RedShift = InbvMaskShift(RedMask); GreenShift = InbvMaskShift(GreenMask); BlueShift = InbvMaskShift(BlueMask);
    RedMax = InbvMaskMax(RedMask >> RedShift); GreenMax = InbvMaskMax(GreenMask >> GreenShift); BlueMax = InbvMaskMax(BlueMask >> BlueShift);

    Bits = Bitmap + Header->biSize;
    if (Header->biBitCount == 4)
    {
        PaletteCount = Header->biClrUsed ? min(Header->biClrUsed, 16UL) : 16;
        Palette = (LPRGBQUAD)Bits;
        Bits += PaletteCount * sizeof(*Palette);
    }
    else if (Header->biCompression == BI_BITFIELDS)
    {
        const ULONG *Masks = (const ULONG *)(Bitmap + sizeof(BITMAPINFOHEADER));

        SourceRedMask = Masks[0];
        SourceGreenMask = Masks[1];
        SourceBlueMask = Masks[2];

        /*
         * V4/V5 headers embed four masks after the common 40-byte header.
         * A 40-byte BITMAPINFOHEADER stores three masks immediately before
         * the pixel array instead.
         */
        if (Header->biSize >= sizeof(BITMAPINFOHEADER) + 4 * sizeof(ULONG))
            SourceAlphaMask = Masks[3];
        else
            Bits += 3 * sizeof(*Masks);

        if (!SourceRedMask || !SourceGreenMask || !SourceBlueMask)
            return FALSE;
    }

    SrcDelta = (ULONG)((((ULONGLONG)SrcWidth * Header->biBitCount + 31) / 32) * 4);
    if (!SrcDelta)
        return FALSE;

    for (ULONG dy = 0; dy < DstHeight; dy++)
    {
        ULONG sy = (ULONG)min((ULONGLONG)SrcHeight - 1,
                              ((ULONGLONG)dy * SrcHeight) / DstHeight);
        ULONG sy1 = (DstHeight < SrcHeight) ? min(sy + 1, SrcHeight - 1) : sy;

        static ULONG LineBuf[1024];
        ULONG produced = 0;
        while (produced < DstWidth)
        {
            ULONG toDo = min((ULONG)1024, DstWidth - produced);
            for (ULONG dx = 0; dx < toDo; dx++)
            {
                ULONG sx0 = (ULONG)min((ULONGLONG)SrcWidth - 1,
                                       ((ULONGLONG)(produced + dx) * SrcWidth) /
                                       DstWidth);
                ULONG sx1 = (DstWidth < SrcWidth) ? min(sx0 + 1, SrcWidth - 1) : sx0;
                INBV_GOP_RGB C00, C10, C01, C11;
                ULONG r, g, b;

                InbvGopReadWordmarkPixel(Bits, SrcDelta, Header->biBitCount,
                                         TopDown, SrcHeight, sx0, sy,
                                         Palette, PaletteCount,
                                         SourceRedMask, SourceGreenMask,
                                         SourceBlueMask, SourceAlphaMask, &C00);
                InbvGopReadWordmarkPixel(Bits, SrcDelta, Header->biBitCount,
                                         TopDown, SrcHeight, sx1, sy,
                                         Palette, PaletteCount,
                                         SourceRedMask, SourceGreenMask,
                                         SourceBlueMask, SourceAlphaMask, &C10);
                InbvGopReadWordmarkPixel(Bits, SrcDelta, Header->biBitCount,
                                         TopDown, SrcHeight, sx0, sy1,
                                         Palette, PaletteCount,
                                         SourceRedMask, SourceGreenMask,
                                         SourceBlueMask, SourceAlphaMask, &C01);
                InbvGopReadWordmarkPixel(Bits, SrcDelta, Header->biBitCount,
                                         TopDown, SrcHeight, sx1, sy1,
                                         Palette, PaletteCount,
                                         SourceRedMask, SourceGreenMask,
                                         SourceBlueMask, SourceAlphaMask, &C11);

                r = (C00.Red + C10.Red + C01.Red + C11.Red) / 4;
                g = (C00.Green + C10.Green + C01.Green + C11.Green) / 4;
                b = (C00.Blue + C10.Blue + C01.Blue + C11.Blue) / 4;

                if (g_Backdrop.Active)
                {
                    ULONG Behind = 255 - (C00.Alpha + C10.Alpha + C01.Alpha + C11.Alpha) / 4;
                    ULONG Color[3];

                    InbvGopSceneBackdrop(DestX + produced + dx, DestY + dy, Color);
                    r = min(r + Color[0] * Behind / INBV_SCENE_PIXEL_MAX, 255);
                    g = min(g + Color[1] * Behind / INBV_SCENE_PIXEL_MAX, 255);
                    b = min(b + Color[2] * Behind / INBV_SCENE_PIXEL_MAX, 255);
                }

                LineBuf[dx] = InbvPackColor(RedMask,GreenMask,BlueMask,
                                             RedShift,GreenShift,BlueShift,
                                             RedMax,GreenMax,BlueMax,
                                             (UCHAR)r,(UCHAR)g,(UCHAR)b);
            }
            VidBufferToScreenBlt((PUCHAR)LineBuf,
                                 DestX + produced,
                                 DestY + dy,
                                 toDo,
                                 1,
                                 toDo * sizeof(ULONG));
            produced += toDo;
        }
    }

    return TRUE;
}

CODE_SEG("INIT")
BOOLEAN
NTAPI
InbvGopHandleBootBitmap(VOID)
{
    LOADER_PARAMETER_FRAMEBUFFER FbInfo;
    VID_DISPLAY_INFO DisplayInfo;
    ULONG Width, Height, Row;
    BOOLEAN WordmarkDrawn;

    if (!InbvGopQueryInfo(&FbInfo))
        return FALSE;

    /* Native 32-bit blits use physical dimensions after rotation. */
    InbvQueryDisplayInfo(&DisplayInfo);
    Width = DisplayInfo.PhysicalWidth;
    Height = DisplayInfo.PhysicalHeight;
    if ((Width == 0) || (Height == 0))
        return FALSE;

    InbvSetTextColor(BV_COLOR_WHITE);
    InbvInstallDisplayStringFilter(InbvGopDisplayFilter);

    InbvGopBackdropSetup(&FbInfo, Width, Height);
    for (Row = 0; g_Backdrop.Active && Row < Height; Row += INBV_SCENE_BLIT_ROWS)
    {
        InbvAcquireLock();
        InbvGopBackdropDraw(Row, Row + INBV_SCENE_BLIT_ROWS);
        InbvReleaseLock();
    }

    WordmarkDrawn = InbvGopDrawWordmark(Width, Height, NULL);
    InbvGopLogoStart(Width, Height);

    if (!WordmarkDrawn)
    {
        static const CHAR LoadingMsg[] = "ReactOS";
        ULONG CharW;
        ULONG msgPx;
        ULONG x;
        ULONG y;

        CharW = DisplayInfo.CharacterWidth ? DisplayInfo.CharacterWidth : 8;
        msgPx = (ULONG)(sizeof(LoadingMsg) - 1) * CharW;
        x = (DisplayInfo.Width > msgPx) ? ((DisplayInfo.Width - msgPx) / 2) : 0;
        y = (ULONG)(DisplayInfo.Height * INBV_WORDMARK_TOP_VPOS + 0.5f);
        VidDisplayStringXY(LoadingMsg, x, y, TRUE);
    }

    InbvEnableDisplayString(FALSE);
    return TRUE;
}
