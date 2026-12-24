/*
 * PROJECT:     LiberNT API tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Test which interface IDispatch of a .NET class stands for
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#include "ComClass.h"
#include <oleauto.h>

static const char Source[] =
    "using System.Runtime.InteropServices;\r\n"
    "[assembly: ComVisible(true)]\r\n"
    "[Guid(\"5b0d6e1c-7a0f-4c43-9d5e-6b1a2f7c9021\"), InterfaceType(ComInterfaceType.InterfaceIsDual)]\r\n"
    "public interface IThing { [DispId(0x2b)] bool Flag { get; set; } [DispId(0x2c)] int Add(int a, int b); }\r\n"
    "[Guid(\"5b0d6e1c-7a0f-4c43-9d5e-6b1a2f7c9022\"), InterfaceType(ComInterfaceType.InterfaceIsDual)]\r\n"
    "public interface IOther { [DispId(7)] int Other(); }\r\n"
    "[ComVisible(false)] public interface IHidden { int Hidden(); }\r\n"
    "[ComVisible(false)] public class Base : IHidden {\r\n"
    "  bool flag; public bool Flag { get { return flag; } set { flag = value; } }\r\n"
    "  public int Add(int a, int b) { return a + b; } public int Other() { return 70; }\r\n"
    "  public int Hidden() { return 1; } public int Own() { return 80; } }\r\n"
    "[ClassInterface(ClassInterfaceType.None), ComDefaultInterface(typeof(IThing))] public class Named : Base, IOther, IThing { }\r\n"
    "[ClassInterface(ClassInterfaceType.None)] public class FirstListed : Base, IThing, IOther { }\r\n"
    "[ClassInterface(ClassInterfaceType.AutoDispatch), ComDefaultInterface(typeof(IThing))] public class NamedAuto : Base, IOther, IThing { }\r\n"
    "[ClassInterface(ClassInterfaceType.None)] public class Derived : Named { }\r\n"
    "public class Automatic : IThing, IOther { public bool Flag { get { return true; } set { } }\r\n"
    "  public int Add(int a, int b) { return a + b; } public int Other() { return 70; } public int Own() { return 80; } }\r\n"
    "public class Parent { public bool Flag { get { return true; } set { } } public int Add(int a, int b) { return a + b; } }\r\n"
    "public class Child : Parent { public int Other() { return 70; } public int Own() { return 80; } }\r\n";

static const PCWSTR ClassNames[] =
{
    L"Named",
    L"FirstListed",
    L"NamedAuto",
    L"Derived",
    L"Automatic",
    L"Child",
};

#define NONE DISPID_UNKNOWN

static const struct
{
    DISPID Flag;
    DISPID Add;
    DISPID Other;
    DISPID Own;
} Ids[RTL_NUMBER_OF(ClassNames)] =
{
    { 0x2b, 0x2c, NONE, NONE },
    { 0x2b, 0x2c, NONE, NONE },
    { 0x2b, 0x2c, NONE, NONE },
    { NONE, NONE, 7, NONE },
    { 0x60020004, 0x60020006, 0x60020007, 0x60020008 },
    { 0x60020004, 0x60020006, 0x60020007, 0x60020008 },
};

static HRESULT Call(IDispatch *Dispatch, DISPID Id, WORD Flags, VARIANT *Arguments, UINT Count, VARIANT *Result)
{
    DISPID Put = DISPID_PROPERTYPUT;
    DISPPARAMS Parameters = { Arguments, NULL, Count, 0 };

    if (Flags == DISPATCH_PROPERTYPUT)
    {
        Parameters.rgdispidNamedArgs = &Put;
        Parameters.cNamedArgs = 1;
    }
    VariantInit(Result);
    return IDispatch_Invoke(Dispatch, Id, &IID_NULL, LOCALE_USER_DEFAULT, Flags, &Parameters,
                            Flags == DISPATCH_PROPERTYPUT ? NULL : Result, NULL, NULL);
}

static void CheckName(UINT Index, IDispatch *Dispatch, PWSTR Name, DISPID Expected)
{
    DISPID Id = 0;
    HRESULT hr;

    hr = IDispatch_GetIDsOfNames(Dispatch, &IID_NULL, &Name, 1, LOCALE_USER_DEFAULT, &Id);
    ok(hr == (Expected == NONE ? DISP_E_UNKNOWNNAME : S_OK), "%S.%S: GetIDsOfNames returned 0x%08lx\n",
       ClassNames[Index], Name, hr);
    ok(Id == Expected, "%S.%S: the id is 0x%lx\n", ClassNames[Index], Name, Id);
}

static void CheckDispatch(UINT Index, REFCLSID ClassId)
{
    PCWSTR Name = ClassNames[Index];
    HRESULT Thing = Ids[Index].Flag == 0x2b ? S_OK : DISP_E_MEMBERNOTFOUND;
    HRESULT Other = Ids[Index].Other == 7 ? S_OK : DISP_E_MEMBERNOTFOUND;
    IDispatch *Dispatch = NULL, *Same = NULL;
    IUnknown *Object = NULL;
    VARIANT Arguments[2], Result;
    HRESULT hr;

    hr = CoCreateInstance(ClassId, NULL, CLSCTX_INPROC_SERVER, &IID_IUnknown, (void **)&Object);
    ok(hr == S_OK, "%S: CoCreateInstance returned 0x%08lx\n", Name, hr);
    if (FAILED(hr))
        return;
    hr = IUnknown_QueryInterface(Object, &IID_IDispatch, (void **)&Dispatch);
    ok(hr == S_OK, "%S: QueryInterface returned 0x%08lx\n", Name, hr);
    if (FAILED(hr))
    {
        IUnknown_Release(Object);
        return;
    }
    hr = IUnknown_QueryInterface(Object, &IID_IDispatch, (void **)&Same);
    ok(hr == S_OK, "%S: QueryInterface returned 0x%08lx\n", Name, hr);
    ok(Same == Dispatch, "%S: IDispatch changed\n", Name);
    if (Same)
        IDispatch_Release(Same);

    CheckName(Index, Dispatch, L"Flag", Ids[Index].Flag);
    CheckName(Index, Dispatch, L"Add", Ids[Index].Add);
    CheckName(Index, Dispatch, L"Other", Ids[Index].Other);
    CheckName(Index, Dispatch, L"Own", Ids[Index].Own);

    V_VT(&Arguments[0]) = VT_BOOL;
    V_BOOL(&Arguments[0]) = VARIANT_TRUE;
    hr = Call(Dispatch, 0x2b, DISPATCH_PROPERTYPUT, Arguments, 1, &Result);
    ok(hr == Thing, "%S: setting the property returned 0x%08lx\n", Name, hr);

    hr = Call(Dispatch, 0x2b, DISPATCH_PROPERTYGET, NULL, 0, &Result);
    ok(hr == Thing, "%S: getting the property returned 0x%08lx\n", Name, hr);
    if (Thing == S_OK)
        ok(V_VT(&Result) == VT_BOOL && V_BOOL(&Result) == VARIANT_TRUE, "%S: the property is %d, %d\n",
           Name, V_VT(&Result), V_BOOL(&Result));

    V_VT(&Arguments[0]) = VT_I4;
    V_I4(&Arguments[0]) = 3;
    V_VT(&Arguments[1]) = VT_I4;
    V_I4(&Arguments[1]) = 2;
    hr = Call(Dispatch, 0x2c, DISPATCH_METHOD, Arguments, 2, &Result);
    ok(hr == Thing, "%S: the method returned 0x%08lx\n", Name, hr);
    if (Thing == S_OK)
        ok(V_VT(&Result) == VT_I4 && V_I4(&Result) == 5, "%S: the sum is %d, %ld\n", Name, V_VT(&Result), V_I4(&Result));

    hr = Call(Dispatch, 7, DISPATCH_METHOD, NULL, 0, &Result);
    ok(hr == Other, "%S: the other method returned 0x%08lx\n", Name, hr);
    if (Other == S_OK)
        ok(V_VT(&Result) == VT_I4 && V_I4(&Result) == 70, "%S: the result is %d, %ld\n", Name, V_VT(&Result), V_I4(&Result));

    IDispatch_Release(Dispatch);
    IUnknown_Release(Object);
}

START_TEST(ComDispatch)
{
    RunComClassTest("ComDispatch", Source, ClassNames, RTL_NUMBER_OF(ClassNames), CheckDispatch);
}
