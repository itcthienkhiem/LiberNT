/*
 * PROJECT:     LiberNT API tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Test arrays passed by reference to .NET methods through COM virtual tables
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#include "ComClass.h"
#include <oaidl.h>

typedef struct IArrays IArrays;

typedef struct
{
    HRESULT (WINAPI *QueryInterface)(IArrays *, REFIID, void **);
    ULONG (WINAPI *AddRef)(IArrays *);
    ULONG (WINAPI *Release)(IArrays *);
    HRESULT (WINAPI *Add)(IArrays *, SAFEARRAY **);
    HRESULT (WINAPI *Grow)(IArrays *, SAFEARRAY **);
    HRESULT (WINAPI *Sum)(IArrays *, SAFEARRAY **, long *);
    HRESULT (WINAPI *Fill)(IArrays *, SAFEARRAY **);
    HRESULT (WINAPI *Clear)(IArrays *, SAFEARRAY **);
} IArraysVtbl;

struct IArrays
{
    const IArraysVtbl *lpVtbl;
};

static const GUID IID_IArrays =
    { 0x5b0d6e2c, 0x7a0f, 0x4c43, { 0x9d, 0x5e, 0x6b, 0x1a, 0x2f, 0x7c, 0x90, 0x11 } };

static const char Source[] =
    "using System; using System.Runtime.InteropServices;\r\n"
    "[assembly: ComVisible(true)]\r\n"
    "[Guid(\"5b0d6e2c-7a0f-4c43-9d5e-6b1a2f7c9011\"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]\r\n"
    "public interface IArrays { void Add(ref int[] values); void Grow(ref byte[] values); int Sum(ref byte[] values);\r\n"
    "  void Fill(ref string[] values); void Clear(ref int[] values); }\r\n"
    "[ClassInterface(ClassInterfaceType.None)]\r\n"
    "public class Arrays : IArrays {\r\n"
    "  public void Add(ref int[] values) { for (int i = 0; i < values.Length; i++) values[i]++; }\r\n"
    "  public void Grow(ref byte[] values) { byte[] longer = new byte[values.Length + 1];\r\n"
    "    values.CopyTo(longer, 0); longer[values.Length] = 9; values = longer; }\r\n"
    "  public int Sum(ref byte[] values) { int sum = 0; foreach (byte value in values) sum += value; return sum; }\r\n"
    "  public void Fill(ref string[] values) { values = new string[] { values == null ? \"null\" : \"array\" }; }\r\n"
    "  public void Clear(ref int[] values) { values = null; } }\r\n";

static const PCWSTR ClassNames[] = { L"Arrays" };

static SAFEARRAY *MakeArray(VARTYPE Type, ULONG Count)
{
    SAFEARRAY *Array = SafeArrayCreateVector(Type, 0, Count);
    LONG i, Value;

    ok(Array != NULL, "SafeArrayCreateVector failed\n");
    for (i = 0; Array && i < (LONG)Count; i++)
    {
        Value = i + 1;
        SafeArrayPutElement(Array, &i, &Value);
    }
    return Array;
}

static void CheckArray(PCSTR Method, SAFEARRAY *Array, const LONG *Values, LONG Count)
{
    LONG Last = -2, i, Value;
    HRESULT hr;

    ok(Array != NULL, "%s: there is no array\n", Method);
    if (!Array)
        return;
    hr = SafeArrayGetUBound(Array, 1, &Last);
    ok(hr == S_OK && Last + 1 == Count, "%s: the last index is %ld, 0x%08lx\n", Method, Last, hr);
    for (i = 0; i < min(Count, Last + 1); i++)
    {
        Value = 0;
        hr = SafeArrayGetElement(Array, &i, &Value);
        ok(hr == S_OK && Value == Values[i], "%s: element %ld is %ld, 0x%08lx\n", Method, i, Value, hr);
    }
}

static void CheckArrays(UINT Index, REFCLSID ClassId)
{
    static const LONG Added[] = { 2, 3, 4 }, Grown[] = { 1, 2, 3, 9 }, Kept[] = { 1, 2, 3 };
    IArrays *Object = NULL;
    SAFEARRAY *Array;
    BSTR Text = NULL;
    LONG Zero = 0;
    long Sum;
    HRESULT hr;

    hr = CoCreateInstance(ClassId, NULL, CLSCTX_INPROC_SERVER, &IID_IArrays, (void **)&Object);
    ok(hr == S_OK, "CoCreateInstance returned 0x%08lx\n", hr);
    if (FAILED(hr))
        return;

    Array = MakeArray(VT_I4, 3);
    hr = Object->lpVtbl->Add(Object, &Array);
    ok(hr == S_OK, "Add returned 0x%08lx\n", hr);
    CheckArray("Add", Array, Added, 3);
    SafeArrayDestroy(Array);

    Array = MakeArray(VT_UI1, 3);
    hr = Object->lpVtbl->Grow(Object, &Array);
    ok(hr == S_OK, "Grow returned 0x%08lx\n", hr);
    CheckArray("Grow", Array, Grown, 4);
    SafeArrayDestroy(Array);

    Array = MakeArray(VT_UI1, 3);
    Sum = -1;
    hr = Object->lpVtbl->Sum(Object, &Array, &Sum);
    ok(hr == S_OK, "Sum returned 0x%08lx\n", hr);
    ok(Sum == 6, "Sum returned %ld\n", Sum);
    CheckArray("Sum", Array, Kept, 3);
    SafeArrayDestroy(Array);

    Array = NULL;
    hr = Object->lpVtbl->Fill(Object, &Array);
    ok(hr == S_OK, "Fill returned 0x%08lx\n", hr);
    ok(Array != NULL, "Fill: there is no array\n");
    if (Array)
    {
        hr = SafeArrayGetElement(Array, &Zero, &Text);
        ok(hr == S_OK && Text && !lstrcmpW(Text, L"null"), "Fill: the element is \"%S\", 0x%08lx\n",
           Text ? Text : L"", hr);
        SysFreeString(Text);
        SafeArrayDestroy(Array);
    }

    Array = MakeArray(VT_I4, 3);
    hr = Object->lpVtbl->Clear(Object, &Array);
    ok(hr == S_OK, "Clear returned 0x%08lx\n", hr);
    ok(Array == NULL, "Clear: the array is %p\n", Array);

    Object->lpVtbl->Release(Object);
}

START_TEST(ComByRefArray)
{
    RunComClassTest("ComByRefArray", Source, ClassNames, RTL_NUMBER_OF(ClassNames), CheckArrays);
}
