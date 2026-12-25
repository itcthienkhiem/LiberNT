/*
 * PROJECT:     LiberNT API tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Test the class interface of .NET classes seen through COM
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#include "ComClass.h"
#include <oaidl.h>

static const char Source[] =
    "using System; using System.Runtime.InteropServices;\r\n"
    "[assembly: ComVisible(true)]\r\n"
    "namespace Shapes {\r\n"
    "public class Plain { public int Number = 5; public byte[] Data = new byte[] { 1, 2, 3 }; public int Value() { return 7; } }\r\n"
    "public class Outer { public class Inner { public int Value() { return 7; } } }\r\n"
    "public class Derived : Plain { }\r\n"
    "[ClassInterface(ClassInterfaceType.None)]\r\n"
    "public class Hidden { public int Value() { return 7; } } }\r\n";

static const PCWSTR ClassNames[] =
{
    L"Shapes.Plain", L"Shapes.Outer+Inner", L"Shapes.Derived", L"Shapes.Hidden"
};

static const IID ClassInterfaces[] =
{
    { 0xcaf459e8, 0x7929, 0x311f, { 0xbc, 0x7b, 0xf5, 0xb1, 0xc8, 0xb3, 0x6e, 0x05 } },
    { 0x68ec2b3e, 0x58e2, 0x3cbf, { 0xba, 0x9b, 0x81, 0x43, 0xe5, 0x5c, 0x68, 0x47 } },
    { 0x0f2b2dcc, 0xc8b0, 0x3887, { 0x82, 0x32, 0xa6, 0x19, 0x0a, 0x90, 0x7d, 0xb3 } },
    { 0x934cc56e, 0x37a7, 0x3b80, { 0xa4, 0xe0, 0xd8, 0x38, 0x8a, 0x29, 0x31, 0xaa } }
};

static void CheckCall(PCWSTR Name, IDispatch *Object)
{
    LPOLESTR Member = (LPOLESTR)L"Value";
    DISPPARAMS Params = { NULL, NULL, 0, 0 };
    DISPID Id = 0;
    VARIANT Result;
    HRESULT hr;

    hr = Object->lpVtbl->GetIDsOfNames(Object, &IID_NULL, &Member, 1, LOCALE_USER_DEFAULT, &Id);
    ok(hr == S_OK, "%S: GetIDsOfNames returned 0x%08lx\n", Name, hr);
    if (FAILED(hr))
        return;
    VariantInit(&Result);
    hr = Object->lpVtbl->Invoke(Object, Id, &IID_NULL, LOCALE_USER_DEFAULT, DISPATCH_METHOD,
                                &Params, &Result, NULL, NULL);
    ok(hr == S_OK, "%S: Invoke returned 0x%08lx\n", Name, hr);
    ok(V_VT(&Result) == VT_I4 && V_I4(&Result) == 7, "%S: the result has type %u and value %ld\n",
       Name, V_VT(&Result), V_I4(&Result));
    VariantClear(&Result);
}

static HRESULT InvokeMember(IDispatch *Object, PCWSTR Member, WORD Flags, DISPPARAMS *Params, VARIANT *Result)
{
    LPOLESTR Names = (LPOLESTR)Member;
    DISPID Id = 0;
    HRESULT hr;

    hr = Object->lpVtbl->GetIDsOfNames(Object, &IID_NULL, &Names, 1, LOCALE_USER_DEFAULT, &Id);
    if (FAILED(hr))
        return hr;
    return Object->lpVtbl->Invoke(Object, Id, &IID_NULL, LOCALE_USER_DEFAULT, Flags, Params, Result, NULL, NULL);
}

static void CheckFields(PCWSTR Name, IDispatch *Object)
{
    DISPID PutId = DISPID_PROPERTYPUT;
    DISPPARAMS Get = { NULL, NULL, 0, 0 };
    DISPPARAMS Put;
    VARIANT Value, Result;
    LONG Upper = -2;
    HRESULT hr;

    VariantInit(&Result);
    hr = InvokeMember(Object, L"Number", DISPATCH_PROPERTYGET, &Get, &Result);
    ok(hr == S_OK, "%S: getting Number returned 0x%08lx\n", Name, hr);
    ok(V_VT(&Result) == VT_I4 && V_I4(&Result) == 5, "%S: Number has type %u and value %ld\n",
       Name, V_VT(&Result), V_I4(&Result));
    VariantClear(&Result);

    V_VT(&Value) = VT_I4;
    V_I4(&Value) = 11;
    Put.rgvarg = &Value;
    Put.rgdispidNamedArgs = &PutId;
    Put.cArgs = 1;
    Put.cNamedArgs = 1;
    hr = InvokeMember(Object, L"Number", DISPATCH_PROPERTYPUT, &Put, NULL);
    ok(hr == S_OK, "%S: setting Number returned 0x%08lx\n", Name, hr);

    hr = InvokeMember(Object, L"number", DISPATCH_METHOD | DISPATCH_PROPERTYGET, &Get, &Result);
    ok(hr == S_OK, "%S: getting number returned 0x%08lx\n", Name, hr);
    ok(V_VT(&Result) == VT_I4 && V_I4(&Result) == 11, "%S: number has type %u and value %ld\n",
       Name, V_VT(&Result), V_I4(&Result));
    VariantClear(&Result);

    hr = InvokeMember(Object, L"Data", DISPATCH_PROPERTYGET, &Get, &Result);
    ok(hr == S_OK, "%S: getting Data returned 0x%08lx\n", Name, hr);
    ok(V_VT(&Result) == (VT_ARRAY | VT_UI1), "%S: Data has type %u\n", Name, V_VT(&Result));
    if (V_VT(&Result) == (VT_ARRAY | VT_UI1))
    {
        hr = SafeArrayGetUBound(V_ARRAY(&Result), 1, &Upper);
        ok(hr == S_OK && Upper == 2, "%S: the last index of Data is %ld, 0x%08lx\n", Name, Upper, hr);
    }
    VariantClear(&Result);
}

static void CheckClassInterface(UINT Index, REFCLSID ClassId)
{
    PCWSTR Name = ClassNames[Index];
    BOOL Hidden = Index == RTL_NUMBER_OF(ClassNames) - 1;
    HRESULT Expected = Hidden ? E_NOINTERFACE : S_OK;
    IDispatch *Created = NULL, *Queried = NULL;
    IUnknown *Unknown = NULL;
    HRESULT hr;

    hr = CoCreateInstance(ClassId, NULL, CLSCTX_INPROC_SERVER, &ClassInterfaces[Index], (void **)&Created);
    ok(hr == Expected, "%S: CoCreateInstance returned 0x%08lx\n", Name, hr);
    if (SUCCEEDED(hr))
    {
        CheckCall(Name, Created);
        if (Index == 0 || Index == 2)
            CheckFields(Name, Created);
        Created->lpVtbl->Release(Created);
    }

    hr = CoCreateInstance(ClassId, NULL, CLSCTX_INPROC_SERVER, &IID_IUnknown, (void **)&Unknown);
    ok(hr == S_OK, "%S: CoCreateInstance for IUnknown returned 0x%08lx\n", Name, hr);
    if (FAILED(hr))
        return;
    hr = Unknown->lpVtbl->QueryInterface(Unknown, &ClassInterfaces[Index], (void **)&Queried);
    ok(hr == Expected, "%S: QueryInterface returned 0x%08lx\n", Name, hr);
    if (SUCCEEDED(hr))
        Queried->lpVtbl->Release(Queried);

    if (Index == 2)
    {
        Queried = NULL;
        hr = Unknown->lpVtbl->QueryInterface(Unknown, &ClassInterfaces[0], (void **)&Queried);
        ok(hr == S_OK, "%S: QueryInterface for the base class returned 0x%08lx\n", Name, hr);
        if (SUCCEEDED(hr))
            Queried->lpVtbl->Release(Queried);
    }
    Unknown->lpVtbl->Release(Unknown);
}

START_TEST(ComClassInterface)
{
    RunComClassTest("ComClassInterface", Source, ClassNames, RTL_NUMBER_OF(ClassNames), CheckClassInterface);
}
