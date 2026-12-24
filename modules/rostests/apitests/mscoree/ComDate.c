/*
 * PROJECT:     LiberNT API tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Test DateTime values that cross COM interfaces through their virtual tables
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#include "ComClass.h"
#include <oaidl.h>

typedef struct IDates IDates;
typedef struct INativeDates INativeDates;

typedef struct
{
    HRESULT (WINAPI *QueryInterface)(IDates *, REFIID, void **);
    ULONG (WINAPI *AddRef)(IDates *);
    ULONG (WINAPI *Release)(IDates *);
    HRESULT (WINAPI *Get)(IDates *, DATE *);
    HRESULT (WINAPI *GetOut)(IDates *, DATE *);
    HRESULT (WINAPI *Step)(IDates *, DATE *);
    HRESULT (WINAPI *Ticks)(IDates *, DATE, LONGLONG *);
    HRESULT (WINAPI *Call)(IDates *, INativeDates *, BSTR *);
} IDatesVtbl;

struct IDates
{
    const IDatesVtbl *lpVtbl;
};

typedef struct
{
    HRESULT (WINAPI *QueryInterface)(INativeDates *, REFIID, void **);
    ULONG (WINAPI *AddRef)(INativeDates *);
    ULONG (WINAPI *Release)(INativeDates *);
    HRESULT (WINAPI *Get)(INativeDates *, DATE *);
    HRESULT (WINAPI *Put)(INativeDates *, DATE);
    HRESULT (WINAPI *Step)(INativeDates *, DATE *);
} INativeDatesVtbl;

struct INativeDates
{
    const INativeDatesVtbl *lpVtbl;
};

static const GUID IID_IDates =
    { 0x5b0d6e2a, 0x7a0f, 0x4c43, { 0x9d, 0x5e, 0x6b, 0x1a, 0x2f, 0x7c, 0x90, 0x11 } };
static const GUID IID_INativeDates =
    { 0x5b0d6e2b, 0x7a0f, 0x4c43, { 0x9d, 0x5e, 0x6b, 0x1a, 0x2f, 0x7c, 0x90, 0x11 } };

static const char Source[] =
    "using System; using System.Globalization; using System.Runtime.InteropServices;\r\n"
    "[assembly: ComVisible(true)]\r\n"
    "[Guid(\"5b0d6e2b-7a0f-4c43-9d5e-6b1a2f7c9011\"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]\r\n"
    "public interface INativeDates { DateTime Get(); void Put(DateTime value); void Step(ref DateTime value); }\r\n"
    "[Guid(\"5b0d6e2a-7a0f-4c43-9d5e-6b1a2f7c9011\"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]\r\n"
    "public interface IDates { DateTime Get(); void GetOut(out DateTime value); void Step(ref DateTime value);\r\n"
    "  long Ticks(DateTime value); [return: MarshalAs(UnmanagedType.BStr)] string Call(INativeDates native); }\r\n"
    "[ClassInterface(ClassInterfaceType.None)]\r\n"
    "public class Dates : IDates {\r\n"
    "  static string Text(DateTime value) { return value.ToString(\"yyyy-MM-dd HH:mm:ss.fff\", CultureInfo.InvariantCulture); }\r\n"
    "  public DateTime Get() { return new DateTime(2000, 1, 1, 12, 0, 0); }\r\n"
    "  public void GetOut(out DateTime value) { value = new DateTime(1899, 12, 29, 6, 0, 0); }\r\n"
    "  public void Step(ref DateTime value) { value = value.AddDays(1); }\r\n"
    "  public long Ticks(DateTime value) { return value.Ticks; }\r\n"
    "  public string Call(INativeDates native) {\r\n"
    "    try {\r\n"
    "      string result = Text(native.Get());\r\n"
    "      native.Put(new DateTime(2000, 1, 2, 18, 0, 0));\r\n"
    "      native.Put(new DateTime());\r\n"
    "      DateTime value = new DateTime(2000, 1, 3); native.Step(ref value);\r\n"
    "      return result + \", \" + Text(value); }\r\n"
    "    catch (Exception e) { return e.GetType().Name; } } }\r\n";

static const PCWSTR ClassNames[] = { L"Dates" };

static DATE Puts[2];
static UINT PutCount;

static HRESULT WINAPI NativeQueryInterface(INativeDates *This, REFIID Id, void **Object)
{
    if (IsEqualIID(Id, &IID_IUnknown) || IsEqualIID(Id, &IID_INativeDates))
    {
        *Object = This;
        return S_OK;
    }
    *Object = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI NativeAddRef(INativeDates *This)
{
    return 2;
}

static ULONG WINAPI NativeRelease(INativeDates *This)
{
    return 1;
}

static HRESULT WINAPI NativeGet(INativeDates *This, DATE *Value)
{
    *Value = -2.75;
    return S_OK;
}

static HRESULT WINAPI NativePut(INativeDates *This, DATE Value)
{
    if (PutCount < RTL_NUMBER_OF(Puts))
        Puts[PutCount] = Value;
    PutCount++;
    return S_OK;
}

static HRESULT WINAPI NativeStep(INativeDates *This, DATE *Value)
{
    ok(*Value == 36528.0, "Step received %f\n", *Value);
    *Value += 0.25;
    return S_OK;
}

static const INativeDatesVtbl NativeVtbl =
{
    NativeQueryInterface,
    NativeAddRef,
    NativeRelease,
    NativeGet,
    NativePut,
    NativeStep,
};

static void CheckDates(UINT Index, REFCLSID ClassId)
{
    INativeDates Native = { &NativeVtbl };
    IDates *Object = NULL;
    BSTR Text = NULL;
    LONGLONG Ticks;
    DATE Value;
    HRESULT hr;

    hr = CoCreateInstance(ClassId, NULL, CLSCTX_INPROC_SERVER, &IID_IDates, (void **)&Object);
    ok(hr == S_OK, "CoCreateInstance returned 0x%08lx\n", hr);
    if (FAILED(hr))
        return;

    Value = -1;
    hr = Object->lpVtbl->Get(Object, &Value);
    ok(hr == S_OK, "Get returned 0x%08lx\n", hr);
    ok(Value == 36526.5, "Get returned the date %f\n", Value);

    Value = -1;
    hr = Object->lpVtbl->GetOut(Object, &Value);
    ok(hr == S_OK, "GetOut returned 0x%08lx\n", hr);
    ok(Value == -1.25, "GetOut returned the date %f\n", Value);

    Value = 36526.5;
    hr = Object->lpVtbl->Step(Object, &Value);
    ok(hr == S_OK, "Step returned 0x%08lx\n", hr);
    ok(Value == 36527.5, "Step returned the date %f\n", Value);

    Ticks = -1;
    hr = Object->lpVtbl->Ticks(Object, 36526.5, &Ticks);
    ok(hr == S_OK, "Ticks returned 0x%08lx\n", hr);
    ok(Ticks == 630823248000000000LL, "Ticks returned %I64d\n", Ticks);

    Ticks = -1;
    hr = Object->lpVtbl->Ticks(Object, -1.25, &Ticks);
    ok(hr == S_OK, "Ticks returned 0x%08lx\n", hr);
    ok(Ticks == 599263704000000000LL, "Ticks returned %I64d\n", Ticks);

    hr = Object->lpVtbl->Call(Object, &Native, &Text);
    ok(hr == S_OK, "Call returned 0x%08lx\n", hr);
    ok(Text && !lstrcmpW(Text, L"1899-12-28 18:00:00.000, 2000-01-03 06:00:00.000"), "Call returned \"%S\"\n",
       Text ? Text : L"");
    ok(PutCount == 2, "Put was called %u times\n", PutCount);
    ok(Puts[0] == 36527.75, "Put received %f\n", Puts[0]);
    ok(Puts[1] == 0.0, "Put received %f\n", Puts[1]);
    SysFreeString(Text);
    Object->lpVtbl->Release(Object);
}

START_TEST(ComDate)
{
    RunComClassTest("ComDate", Source, ClassNames, RTL_NUMBER_OF(ClassNames), CheckDates);
}
