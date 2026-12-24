/*
 * PROJECT:     LiberNT host-native tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     The boot screen is colored to its edges, the animation blends into it and a firmware logo stays alone
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#include "ntos/inbv/inbvgop.c"
#include <hostrt.h>
#include <setjmp.h>

#define MAX_WIDTH  1920
#define MAX_HEIGHT 1200
#define MARKER     0x00123456

static ULONG Screen[MAX_WIDTH * MAX_HEIGHT];
static ULONG Kept[MAX_WIDTH * MAX_HEIGHT];
static ULONG ScreenWidth, ScreenHeight;
static jmp_buf ThreadEnd;
static BOOLEAN FirmwareLogo, Owned;
static ULONG Frames, LastFrame, CompleteFrame, KeepFrame, OutOfBounds, Locked, LockErrors;
static struct { BITMAPINFOHEADER Header; ULONG Masks[4]; ULONG Bits[484 * 100]; } Wordmark;
static ULONG Before[MAX_WIDTH * MAX_HEIGHT];
static BOOLEAN ThreadCreated;

BOOLEAN NTAPI InbvIsBootDriverInstalled(VOID) { return TRUE; }
INBV_DISPLAY_STATE NTAPI InbvGetDisplayState(VOID) { return Owned ? INBV_DISPLAY_STATE_OWNED : INBV_DISPLAY_STATE_LOST; }
BOOLEAN NTAPI InbvQueryBgrtInfo(PLOADER_PARAMETER_BGRT Info) { (void)Info; return FirmwareLogo; }
PUCHAR NTAPI InbvGetResourceAddress(ULONG Resource) { (void)Resource; return (PUCHAR)&Wordmark; }
VOID NTAPI InbvAcquireLock(VOID) { LockErrors += Locked; Locked = 1; }
VOID NTAPI InbvReleaseLock(VOID) { LockErrors += !Locked; Locked = 0; }

BOOLEAN NTAPI InbvGetGopFrameBufferInfo(PLOADER_PARAMETER_FRAMEBUFFER FrameBuffer)
{
    RtlZeroMemory(FrameBuffer, sizeof(*FrameBuffer));
    FrameBuffer->FrameBufferSize = ScreenWidth * ScreenHeight * sizeof(ULONG);
    FrameBuffer->HorizontalResolution = ScreenWidth;
    FrameBuffer->VerticalResolution = ScreenHeight;
    FrameBuffer->RedMask = 0x00FF0000;
    FrameBuffer->GreenMask = 0x0000FF00;
    FrameBuffer->BlueMask = 0x000000FF;
    FrameBuffer->Dpi = LOADER_PARAMETER_FRAMEBUFFER_DPI_DEFAULT;
    return TRUE;
}

BOOLEAN NTAPI InbvQueryDisplayInfo(PVID_DISPLAY_INFO DisplayInfo)
{
    RtlZeroMemory(DisplayInfo, sizeof(*DisplayInfo));
    DisplayInfo->PhysicalWidth = DisplayInfo->Width = ScreenWidth;
    DisplayInfo->PhysicalHeight = DisplayInfo->Height = ScreenHeight;
    DisplayInfo->CharacterWidth = 8;
    DisplayInfo->CharacterHeight = 13;
    return TRUE;
}

VOID NTAPI VidSolidColorFill(ULONG Left, ULONG Top, ULONG Right, ULONG Bottom, UCHAR Color)
{
    (void)Left; (void)Top; (void)Right; (void)Bottom; (void)Color;
}

VOID NTAPI VidBufferToScreenBlt(PUCHAR Buffer, ULONG Left, ULONG Top, ULONG Width, ULONG Height, ULONG Delta)
{
    ULONG x, y;

    LockErrors += !Locked;
    for (y = 0; y < Height; y++)
    {
        for (x = 0; x < Width; x++)
        {
            if (Left + x >= ScreenWidth || Top + y >= ScreenHeight)
                OutOfBounds++;
            else
                Screen[(Top + y) * MAX_WIDTH + Left + x] = ((PULONG)(Buffer + y * Delta))[x];
        }
    }
}

VOID NTAPI InbvSetTextColor(ULONG Color) { (void)Color; }
VOID NTAPI InbvInstallDisplayStringFilter(INBV_DISPLAY_STRING_FILTER Filter) { (void)Filter; }
BOOLEAN NTAPI InbvEnableDisplayString(BOOLEAN Enable) { (void)Enable; return TRUE; }
NTSTATUS NTAPI PsCreateSystemThread(PHANDLE Thread, ULONG Access, POBJECT_ATTRIBUTES Attributes, HANDLE Process,
                                    PCLIENT_ID ClientId, PKSTART_ROUTINE Start, PVOID Context)
{
    (void)Access; (void)Attributes; (void)Process; (void)ClientId; (void)Context;
    ThreadCreated = Start == InbvGopLogoThread;
    *Thread = (HANDLE)(ULONG_PTR)4;
    return STATUS_SUCCESS;
}
NTSTATUS NTAPI ZwClose(HANDLE Handle) { (void)Handle; return STATUS_SUCCESS; }

BOOLEAN NTAPI VidRenderStatusText(PCSTR String, PUCHAR Coverage, ULONG Width, ULONG Height)
{
    (void)String;
    memset(Coverage, 0, (SIZE_T)Width * Height);
    memset(Coverage + Width / 4, 255, Width / 2);
    return TRUE;
}

static VOID SaveFrame(VOID)
{
    PCSTR Folder = getenv("BOOT_ANIMATION_FRAMES");
    char Name[512];
    FILE *File;
    ULONG x, y;

    if (!Folder)
        return;
    snprintf(Name, sizeof(Name), "%s/f%03u.ppm", Folder, (unsigned)Frames);
    File = fopen(Name, "wb");
    if (!File)
        return;
    fprintf(File, "P6 %u %u 255\n", (unsigned)ScreenWidth, (unsigned)ScreenHeight);
    for (y = 0; y < ScreenHeight; y++)
    {
        for (x = 0; x < ScreenWidth; x++)
        {
            ULONG Pixel = Screen[y * MAX_WIDTH + x] == MARKER ? 0 : Screen[y * MAX_WIDTH + x];
            UCHAR Bytes[3] = { (UCHAR)(Pixel >> 16), (UCHAR)(Pixel >> 8), (UCHAR)Pixel };
            fwrite(Bytes, 1, 3, File);
        }
    }
    fclose(File);
}

NTSTATUS KeWaitForSingleObject(PVOID Object, KWAIT_REASON Reason, KPROCESSOR_MODE Mode, BOOLEAN Alertable, PLARGE_INTEGER Timeout)
{
    (void)Object; (void)Reason; (void)Mode; (void)Alertable;
    HOST_CHECK_MSG(Timeout && Timeout->QuadPart < 0, "the animation does not sleep between two frames");
    SaveFrame();
    if (Frames == KeepFrame)
        RtlCopyMemory(Kept, Screen, sizeof(Kept));
    Frames++;
    if (Frames % 4 == 0)
        InbvIndicateProgress();
    if (Frames == CompleteFrame)
        InbvGopLogoComplete();
    HostSetInterruptTime(HostGetInterruptTime() + (ULONG64)-Timeout->QuadPart);
    return Frames == LastFrame ? STATUS_SUCCESS : STATUS_TIMEOUT;
}

NTSTATUS NTAPI PsTerminateSystemThread(NTSTATUS Status) { (void)Status; longjmp(ThreadEnd, 1); }

static ULONG Brightness(const ULONG *Pixels, ULONG x, ULONG y)
{
    ULONG Pixel = Pixels[y * MAX_WIDTH + x];
    return (Pixel >> 16 & 255) + (Pixel >> 8 & 255) + (Pixel & 255);
}

static VOID Run(ULONG Width, ULONG Height, BOOLEAN Logo, ULONG Count)
{
    INBV_LOGO_STATE Place;
    ULONG x, y, Outside = 0, Moved = 0, Colored = 0, Seam = 0, Mark = 0, Unpainted = 0, Darkest = 765, Leftover = 0;

    ScreenWidth = Width;
    ScreenHeight = Height;
    FirmwareLogo = Logo;
    Owned = TRUE;
    Frames = OutOfBounds = 0;
    LastFrame = Count;
    KeepFrame = Count / 2;
    CompleteFrame = Count * 2 / 3;
    g_LogoTarget = 0;
    HostPoolAllocations = HostPoolFrees = 0;
    Wordmark.Header.biSize = FIELD_OFFSET(__typeof__(Wordmark), Bits);
    Wordmark.Header.biCompression = BI_BITFIELDS;
    Wordmark.Masks[0] = 0x00FF0000;
    Wordmark.Masks[1] = 0x0000FF00;
    Wordmark.Masks[2] = 0x000000FF;
    Wordmark.Masks[3] = 0xFF000000;
    Wordmark.Header.biWidth = 484;
    Wordmark.Header.biHeight = 100;
    Wordmark.Header.biPlanes = 1;
    Wordmark.Header.biBitCount = 32;
    for (x = 0; x < RTL_NUMBER_OF(Screen); x++)
        Screen[x] = MARKER;

    g_LogoReady = ThreadCreated = FALSE;
    HOST_CHECK_MSG(InbvGopHandleBootBitmap() && ThreadCreated, "%ux%u: the animation could not be set up", Width, Height);
    Place = g_Logo;
    for (y = 0; y < Height && !Logo; y++)
    {
        for (x = 0; x < Width; x++)
        {
            Unpainted += Screen[y * MAX_WIDTH + x] == MARKER;
            Darkest = min(Darkest, Brightness(Screen, x, y));
        }
    }
    HOST_CHECK_MSG(Unpainted == 0, "%ux%u: %u pixels have no background", Width, Height, Unpainted);
    HOST_CHECK_MSG(Darkest > 180, "%ux%u: the background is dark, brightness %u", Width, Height, Darkest);
    HOST_CHECK(!Locked);
    LockErrors = 0;
    RtlCopyMemory(Before, Screen, sizeof(Before));
    HOST_CHECK(InbvGopDisplayStatus("driver.sys"));
    HOST_CHECK_MSG(memcmp(Before, Screen, sizeof(Before)) != 0, "%ux%u: the status text is not drawn", Width, Height);
    InbvGopEraseStatus();
    if (!Logo)
        HOST_CHECK_MSG(memcmp(Before, Screen, sizeof(Before)) == 0, "%ux%u: the status text leaves a trace", Width, Height);
    else
        RtlCopyMemory(Before, Screen, sizeof(Before));
    HOST_CHECK_MSG(Place.Top + Place.Height <= g_Status.PixelTop, "%ux%u: the animation covers the status text", Width, Height);
    if (!Logo)
    {
        INBV_GOP_RECT Text;
        HOST_CHECK_MSG(InbvGopComputeWordmarkRect(Width, Height, LOADER_PARAMETER_FRAMEBUFFER_DPI_DEFAULT, &Text) &&
                       Text.Y + Text.Height <= Place.Top, "%ux%u: the animation covers the system name", Width, Height);
        HOST_CHECK_MSG(Place.Ribbons != 0, "%ux%u: there is no animation", Width, Height);
    }
    else
    {
        HOST_CHECK_MSG(Place.Ribbons == 0 && Place.Top > Height * 3 / 5, "the animation covers the firmware logo");
    }

    if (!setjmp(ThreadEnd))
        InbvGopLogoThread(NULL);
    HOST_CHECK_MSG(Frames == Count, "%ux%u: %u frames", Width, Height, Frames);
    HOST_CHECK_MSG(OutOfBounds == 0, "%ux%u: %u pixels outside the screen", Width, Height, OutOfBounds);

    for (y = 0; y < Height; y++)
    {
        for (x = 0; x < Width; x++)
        {
            BOOLEAN Inside = x >= Place.Left && x < Place.Left + Place.Width && y >= Place.Top && y < Place.Top + Place.Height;
            ULONG Pixel = Screen[y * MAX_WIDTH + x];

            if (!Inside)
            {
                Outside += Pixel != Before[y * MAX_WIDTH + x];
                continue;
            }
            Moved += Pixel != Kept[y * MAX_WIDTH + x];
            Colored += Brightness(Screen, x, y) > 60;
            if (y == Place.Top || y == Place.Top + Place.Height - 1)
                Seam = max(Seam, (ULONG)abs((int)Brightness(Screen, x, y) - (int)Brightness(Before, x, y)));
        }
    }
    HOST_CHECK_MSG(Outside == 0, "%ux%u: %u pixels changed outside the animation", Width, Height, Outside);
    if (!Logo)
    {
        HOST_CHECK_MSG(Moved > Place.Width * Place.Height / 4, "%ux%u: only %u pixels moved", Width, Height, Moved);
        HOST_CHECK_MSG(Colored > Place.Width * Place.Height / 8, "%ux%u: only %u pixels are lit", Width, Height, Colored);
        HOST_CHECK_MSG(Seam <= 6, "%ux%u: the edge of the animation shows, difference %u", Width, Height, Seam);
    }
    x = Place.Left + Place.MarkLeft + Place.MarkWidth / 10;
    y = Place.Top + Place.MarkTop + Place.MarkHeight * 9 / 10;
    Mark = Brightness(Screen, x, y);
    HOST_CHECK_MSG(Mark > 600, "%ux%u: the finished mark is not lit, brightness %u", Width, Height, Mark);
    HOST_CHECK_MSG(LockErrors == 0, "the screen was drawn without the display lock");
    InbvGopClearStatus();
    for (y = g_Status.PixelTop; y < Height && !Logo; y++)
    {
        for (x = 0; x < Width; x++)
            Leftover += Screen[y * MAX_WIDTH + x] != Before[y * MAX_WIDTH + x];
    }
    HOST_CHECK_MSG(Leftover == 0, "%ux%u: %u pixels under the status text are left over", Width, Height, Leftover);
    HOST_CHECK_MSG(HostPoolAllocations == HostPoolFrees, "%ux%u: %u of %u buffers were freed", Width, Height,
                   HostPoolFrees, HostPoolAllocations);
}

int main(void)
{
    ULONG Fail;

    Run(1024, 768, FALSE, getenv("BOOT_ANIMATION_FRAMES") ? 150 : 24);
    if (getenv("BOOT_ANIMATION_FRAMES"))
        return HOST_CHECK_DONE();
    Run(640, 480, FALSE, 12);
    Run(1920, 1080, FALSE, 12);
    Run(1024, 768, TRUE, 12);

    for (Fail = 0; Fail < 6; Fail++)
    {
        FirmwareLogo = FALSE;
        HostPoolAllocations = HostPoolFrees = 0;
        HostPoolFailAfter = (LONG)Fail;
        if (!InbvGopLogoSetup(1024, 768))
            InbvGopLogoResetState();
        HostPoolFailAfter = -1;
        InbvGopLogoResetState();
        InbvGopClearStatus();
        HOST_CHECK_MSG(HostPoolAllocations == HostPoolFrees, "allocation %u failing leaks a buffer", Fail);
    }
    return HOST_CHECK_DONE();
}
