/*
 * PROJECT:     LiberNT API tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Test the arrays IDispatch calls of .NET methods return
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#include "ComClass.h"

#define NO_ARRAY -1

typedef struct
{
    PCWSTR Method;
    HRESULT Result;
    VARTYPE Type;
    LONG Count;
    VARTYPE Elements[4];
} CALL;

static const char Source[] =
    "using System; using System.Runtime.InteropServices;\r\n"
    "[assembly: ComVisible(true)]\r\n"
    "public class Item { }\r\n"
    "public class Maker {\r\n"
    "  public string[] Texts() { return new string[] { \"a\", null, \"\", \"b\" }; }\r\n"
    "  public object[] Objects() { return new object[] { 1, null, \"b\", true }; }\r\n"
    "  public Item[] Items() { return new Item[] { new Item(), null }; }\r\n"
    "  public int[] Numbers() { return new int[] { 1, 2 }; }\r\n"
    "  public string[] Empty() { return new string[0]; }\r\n"
    "  public string[] Nothing() { return null; }\r\n"
    "  public object[] NoObjects() { return null; }\r\n"
    "  public int[] NoNumbers() { return null; }\r\n"
    "  public Item[] NoItems() { return null; }\r\n"
    "  public string NoText() { return null; }\r\n"
    "  public object NoObject() { return null; }\r\n"
    "  public Item NoItem() { return null; }\r\n"
    "  public object[] Strange() { return new object[] { 1, new Guid() }; } }\r\n";

static const PCWSTR ClassNames[] = { L"Maker" };

static const CALL Calls[] =
{
    { L"Texts", S_OK, VT_ARRAY | VT_BSTR, 4, { VT_BSTR, VT_EMPTY, VT_BSTR, VT_BSTR } },
    { L"Objects", S_OK, VT_ARRAY | VT_VARIANT, 4, { VT_I4, VT_EMPTY, VT_BSTR, VT_BOOL } },
    { L"Items", S_OK, VT_ARRAY | VT_UNKNOWN, 2, { VT_UNKNOWN, VT_EMPTY } },
    { L"Numbers", S_OK, VT_ARRAY | VT_I4, 2, { VT_I4, VT_I4 } },
    { L"Empty", S_OK, VT_ARRAY | VT_BSTR, 0 },
    { L"Nothing", S_OK, VT_ARRAY | VT_BSTR, NO_ARRAY },
    { L"NoObjects", S_OK, VT_ARRAY | VT_VARIANT, NO_ARRAY },
    { L"NoNumbers", S_OK, VT_ARRAY | VT_I4, NO_ARRAY },
    { L"NoItems", S_OK, VT_ARRAY | VT_UNKNOWN, NO_ARRAY },
    { L"NoText", S_OK, VT_EMPTY, NO_ARRAY },
    { L"NoObject", S_OK, VT_EMPTY, NO_ARRAY },
    { L"NoItem", S_OK, VT_DISPATCH, NO_ARRAY },
    { L"Strange", S_OK, VT_ARRAY | VT_VARIANT, 2, { VT_I4, VT_RECORD } },
};

static void CheckElement(const CALL *Call, SAFEARRAY *Array, LONG Index)
{
    VARTYPE Expected = Call->Elements[Index];
    VARIANT Element;
    PVOID Pointer = NULL;
    HRESULT hr;

    VariantInit(&Element);
    if (Call->Type == (VT_ARRAY | VT_VARIANT))
    {
        hr = SafeArrayGetElement(Array, &Index, &Element);
        ok(V_VT(&Element) == Expected, "%S: element %ld has type %d\n", Call->Method, Index, V_VT(&Element));
        VariantClear(&Element);
    }
    else if (Expected == VT_I4)
    {
        hr = SafeArrayGetElement(Array, &Index, &V_I4(&Element));
        ok(V_I4(&Element) == Index + 1, "%S: element %ld is %ld\n", Call->Method, Index, V_I4(&Element));
    }
    else
    {
        hr = SafeArrayPtrOfIndex(Array, &Index, &Pointer);
        ok(Pointer && !*(PVOID *)Pointer == (Expected == VT_EMPTY), "%S: element %ld is wrong\n", Call->Method, Index);
    }
    ok(hr == S_OK, "%S: reading element %ld returned 0x%08lx\n", Call->Method, Index, hr);
}

static void CheckCall(IDispatch *Dispatch, const CALL *Call)
{
    DISPPARAMS Parameters = { NULL, NULL, 0, 0 };
    PWSTR Name = (PWSTR)Call->Method;
    LONG Last = -1, i;
    DISPID Id = 0;
    VARIANT Result;
    HRESULT hr;

    hr = IDispatch_GetIDsOfNames(Dispatch, &IID_NULL, &Name, 1, LOCALE_USER_DEFAULT, &Id);
    ok(hr == S_OK, "%S: GetIDsOfNames returned 0x%08lx\n", Name, hr);

    VariantInit(&Result);
    hr = IDispatch_Invoke(Dispatch, Id, &IID_NULL, LOCALE_USER_DEFAULT, DISPATCH_METHOD, &Parameters, &Result, NULL, NULL);
    ok(hr == Call->Result, "%S: Invoke returned 0x%08lx\n", Name, hr);
    ok(V_VT(&Result) == Call->Type, "%S: the result has type 0x%x\n", Name, V_VT(&Result));
    if (Call->Count == NO_ARRAY)
        ok(V_UNKNOWN(&Result) == NULL, "%S: the result is not empty\n", Name);
    else if (V_VT(&Result) == Call->Type)
    {
        hr = SafeArrayGetUBound(V_ARRAY(&Result), 1, &Last);
        ok(hr == S_OK && Last + 1 == Call->Count, "%S: the last index is %ld, 0x%08lx\n", Name, Last, hr);
        for (i = 0; i < min(Call->Count, Last + 1); i++)
            CheckElement(Call, V_ARRAY(&Result), i);
    }
    VariantClear(&Result);
}

static void CheckArrays(UINT Index, REFCLSID ClassId)
{
    IDispatch *Dispatch = NULL;
    HRESULT hr;
    UINT i;

    hr = CoCreateInstance(ClassId, NULL, CLSCTX_INPROC_SERVER, &IID_IDispatch, (void **)&Dispatch);
    ok(hr == S_OK, "%S: CoCreateInstance returned 0x%08lx\n", ClassNames[Index], hr);
    if (FAILED(hr))
        return;
    for (i = 0; i < RTL_NUMBER_OF(Calls); i++)
        CheckCall(Dispatch, &Calls[i]);
    IDispatch_Release(Dispatch);
}

START_TEST(ComArray)
{
    RunComClassTest("ComArray", Source, ClassNames, RTL_NUMBER_OF(ClassNames), CheckArrays);
}
