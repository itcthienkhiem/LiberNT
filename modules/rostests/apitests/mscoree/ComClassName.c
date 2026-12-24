/*
 * PROJECT:     LiberNT API tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Test which registered class names COM activation of .NET classes accepts
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#include "ComClass.h"

typedef struct IClassNumber IClassNumber;

typedef struct
{
    HRESULT (WINAPI *QueryInterface)(IClassNumber *, REFIID, void **);
    ULONG (WINAPI *AddRef)(IClassNumber *);
    ULONG (WINAPI *Release)(IClassNumber *);
    HRESULT (WINAPI *GetNumber)(IClassNumber *, INT *);
} IClassNumberVtbl;

struct IClassNumber
{
    const IClassNumberVtbl *lpVtbl;
};

static const GUID IID_IClassNumber =
    { 0x5b0d6e1c, 0x7a0f, 0x4c43, { 0x9d, 0x5e, 0x6b, 0x1a, 0x2f, 0x7c, 0x90, 0x11 } };

static const char Source[] =
    "using System.Runtime.InteropServices;\r\n"
    "[assembly: ComVisible(true)]\r\n"
    "[Guid(\"5b0d6e1c-7a0f-4c43-9d5e-6b1a2f7c9011\"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]\r\n"
    "public interface IClassNumber { void GetNumber(out int number); }\r\n"
    "[ClassInterface(ClassInterfaceType.None)]\r\n"
    "public class Bare : IClassNumber { public void GetNumber(out int number) { number = 1; }\r\n"
    "  [ClassInterface(ClassInterfaceType.None)]\r\n"
    "  public class Inner : IClassNumber { public void GetNumber(out int number) { number = 2; } } }\r\n"
    "namespace First.Second {\r\n"
    "  [ClassInterface(ClassInterfaceType.None)]\r\n"
    "  public class Outer : IClassNumber { public void GetNumber(out int number) { number = 3; }\r\n"
    "    [ClassInterface(ClassInterfaceType.None)]\r\n"
    "    public class Inner : IClassNumber { public void GetNumber(out int number) { number = 4; }\r\n"
    "      [ClassInterface(ClassInterfaceType.None)]\r\n"
    "      public class Deep : IClassNumber { public void GetNumber(out int number) { number = 5; } } } } }\r\n";

static const PCWSTR ClassNames[] =
{
    L"First.Second.Outer",
    L"First.Second.Outer+Inner",
    L"First.Second.Outer+Inner+Deep",
    L"Bare",
    L"Bare+Inner",
    L"First.Second.Outer+Missing",
    L"Missing",
};

static const INT Numbers[RTL_NUMBER_OF(ClassNames)] = { 3, 4, 5, 1, 2, 0, 0 };

static void CheckNumber(UINT Index, REFCLSID ClassId)
{
    IClassNumber *Object = NULL;
    INT Number = -1;
    HRESULT hr;

    hr = CoCreateInstance(ClassId, NULL, CLSCTX_INPROC_SERVER, &IID_IClassNumber, (void **)&Object);
    if (!Numbers[Index])
    {
        ok(FAILED(hr), "%S: CoCreateInstance returned 0x%08lx\n", ClassNames[Index], hr);
        ok(Object == NULL, "%S: there is an object\n", ClassNames[Index]);
        return;
    }

    ok(hr == S_OK, "%S: CoCreateInstance returned 0x%08lx\n", ClassNames[Index], hr);
    if (FAILED(hr))
        return;
    hr = Object->lpVtbl->GetNumber(Object, &Number);
    ok(hr == S_OK, "%S: GetNumber returned 0x%08lx\n", ClassNames[Index], hr);
    ok(Number == Numbers[Index], "%S: the number is %d\n", ClassNames[Index], Number);
    Object->lpVtbl->Release(Object);
}

START_TEST(ComClassName)
{
    RunComClassTest("ComClassName", Source, ClassNames, RTL_NUMBER_OF(ClassNames), CheckNumber);
}
