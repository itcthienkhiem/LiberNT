/*
 * PROJECT:     LiberNT API tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Test the connection points that a .NET class offers for its events
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#include "ComClass.h"
#include <oleauto.h>
#include <ocidl.h>
#include <olectl.h>

static const char Source[] =
    "using System; using System.Runtime.InteropServices;\r\n"
    "[assembly: ComVisible(true)]\r\n"
    "[Guid(\"5b0d6e1c-7a0f-4c43-9d5e-6b1a2f7c9031\"), InterfaceType(ComInterfaceType.InterfaceIsIDispatch)]\r\n"
    "public interface IEvents { [DispId(1)] void Plain(); [DispId(2)] void Values(int number, string text, bool flag, object thing);\r\n"
    "  [DispId(3)] void Change(ref int number, ref bool flag); [DispId(9)] void Unknown(); }\r\n"
    "[Guid(\"5b0d6e1c-7a0f-4c43-9d5e-6b1a2f7c9032\"), InterfaceType(ComInterfaceType.InterfaceIsIDispatch)]\r\n"
    "public interface IMore { [DispId(4)] void Extra(); }\r\n"
    "[Guid(\"5b0d6e1c-7a0f-4c43-9d5e-6b1a2f7c9033\"), InterfaceType(ComInterfaceType.InterfaceIsDual)]\r\n"
    "public interface IRaise { [DispId(1)] int Raise(int which); }\r\n"
    "public delegate void ValuesHandler(int number, string text, bool flag, object thing);\r\n"
    "public delegate void ChangeHandler(ref int number, ref bool flag);\r\n"
    "[ClassInterface(ClassInterfaceType.None), ComSourceInterfaces(typeof(IEvents), typeof(IMore))]\r\n"
    "public class Sender : IRaise { public event Action Plain; public event ValuesHandler Values; public event ChangeHandler Change; public event Action Extra;\r\n"
    "  public int Raise(int which) { int number = 5; bool flag = false; switch (which) {\r\n"
    "    case 1: if (Plain == null) return -1; Plain(); return 1;\r\n"
    "    case 2: if (Values == null) return -1; Values(7, \"text\", true, 8.5); return 2;\r\n"
    "    case 3: if (Change == null) return -1; Change(ref number, ref flag); return flag ? number : 0;\r\n"
    "    case 5: if (Values == null) return -1; Values(0, null, false, null); return 5;\r\n"
    "    default: if (Extra == null) return -1; Extra(); return 4; } } }\r\n"
    "[ClassInterface(ClassInterfaceType.None)] public class Heir : Sender { }\r\n"
    "[ClassInterface(ClassInterfaceType.None)] public class Silent : IRaise { public int Raise(int which) { return 0; } }\r\n";

static const PCWSTR ClassNames[] =
{
    L"Sender",
    L"Heir",
    L"Silent",
};

static const GUID IID_IEvents = { 0x5b0d6e1c, 0x7a0f, 0x4c43, { 0x9d, 0x5e, 0x6b, 0x1a, 0x2f, 0x7c, 0x90, 0x31 } };
static const GUID IID_IMore = { 0x5b0d6e1c, 0x7a0f, 0x4c43, { 0x9d, 0x5e, 0x6b, 0x1a, 0x2f, 0x7c, 0x90, 0x32 } };

typedef struct
{
    IDispatch IDispatch_iface;
    const GUID *Interface;
    LONG References;
    HRESULT Answer;
    UINT Calls;
    DISPID Id;
    WORD Flags;
    UINT Count;
    UINT Named;
    VARIANT Arguments[4];
} SINK;

static HRESULT WINAPI SinkQueryInterface(IDispatch *This, REFIID Id, void **Object)
{
    SINK *Sink = CONTAINING_RECORD(This, SINK, IDispatch_iface);

    *Object = NULL;
    if (!IsEqualGUID(Id, &IID_IUnknown) &&
        (!Sink->Interface || (!IsEqualGUID(Id, &IID_IDispatch) && !IsEqualGUID(Id, Sink->Interface))))
        return E_NOINTERFACE;
    InterlockedIncrement(&Sink->References);
    *Object = This;
    return S_OK;
}

static ULONG WINAPI SinkAddRef(IDispatch *This)
{
    return InterlockedIncrement(&CONTAINING_RECORD(This, SINK, IDispatch_iface)->References);
}

static ULONG WINAPI SinkRelease(IDispatch *This)
{
    return InterlockedDecrement(&CONTAINING_RECORD(This, SINK, IDispatch_iface)->References);
}

static HRESULT WINAPI SinkGetTypeInfoCount(IDispatch *This, UINT *Count)
{
    *Count = 0;
    return S_OK;
}

static HRESULT WINAPI SinkGetTypeInfo(IDispatch *This, UINT Index, LCID Locale, ITypeInfo **Info)
{
    *Info = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI SinkGetIDsOfNames(IDispatch *This, REFIID Id, LPOLESTR *Names, UINT Count, LCID Locale, DISPID *Ids)
{
    return E_NOTIMPL;
}

static HRESULT WINAPI SinkInvoke(IDispatch *This, DISPID Id, REFIID Reserved, LCID Locale, WORD Flags,
                                 DISPPARAMS *Parameters, VARIANT *Result, EXCEPINFO *Exception, UINT *Bad)
{
    SINK *Sink = CONTAINING_RECORD(This, SINK, IDispatch_iface);
    UINT i;

    Sink->Calls++;
    Sink->Id = Id;
    Sink->Flags = Flags;
    Sink->Count = Parameters->cArgs;
    Sink->Named = Parameters->cNamedArgs;
    for (i = 0; i < Parameters->cArgs && i < RTL_NUMBER_OF(Sink->Arguments); i++)
        VariantCopyInd(&Sink->Arguments[i], &Parameters->rgvarg[i]);
    if (Id == 3 && Parameters->cArgs == 2)
    {
        ok(V_VT(&Parameters->rgvarg[0]) == (VT_BYREF | VT_BOOL), "The flag has type 0x%x\n", V_VT(&Parameters->rgvarg[0]));
        ok(V_VT(&Parameters->rgvarg[1]) == (VT_BYREF | VT_I4), "The number has type 0x%x\n", V_VT(&Parameters->rgvarg[1]));
        if (V_VT(&Parameters->rgvarg[0]) == (VT_BYREF | VT_BOOL))
            *V_BOOLREF(&Parameters->rgvarg[0]) = VARIANT_TRUE;
        if (V_VT(&Parameters->rgvarg[1]) == (VT_BYREF | VT_I4))
            *V_I4REF(&Parameters->rgvarg[1]) = 11;
    }
    return Sink->Answer;
}

static IDispatchVtbl SinkVtbl =
{
    SinkQueryInterface,
    SinkAddRef,
    SinkRelease,
    SinkGetTypeInfoCount,
    SinkGetTypeInfo,
    SinkGetIDsOfNames,
    SinkInvoke,
};

static void InitSink(SINK *Sink, const GUID *Interface)
{
    ZeroMemory(Sink, sizeof(*Sink));
    Sink->IDispatch_iface.lpVtbl = &SinkVtbl;
    Sink->Interface = Interface;
    Sink->References = 1;
}

static INT Raise(IDispatch *Dispatch, INT Which, HRESULT *hr)
{
    VARIANT Argument, Result;
    DISPPARAMS Parameters = { &Argument, NULL, 1, 0 };

    V_VT(&Argument) = VT_I4;
    V_I4(&Argument) = Which;
    VariantInit(&Result);
    *hr = IDispatch_Invoke(Dispatch, 1, &IID_NULL, LOCALE_USER_DEFAULT, DISPATCH_METHOD, &Parameters, &Result, NULL, NULL);
    return V_VT(&Result) == VT_I4 ? V_I4(&Result) : -100;
}

static void CheckConnection(IDispatch *Dispatch, IConnectionPoint *Point)
{
    SINK First, Other, Deaf;
    DWORD Cookie = 0, Refused = 0;
    HRESULT hr;
    INT Value;

    InitSink(&First, &IID_IEvents);
    InitSink(&Other, &IID_IDispatch);
    InitSink(&Deaf, NULL);

    Value = Raise(Dispatch, 1, &hr);
    ok(hr == S_OK && Value == -1, "Without a sink: 0x%08lx, %d\n", hr, Value);

    hr = IConnectionPoint_Advise(Point, (IUnknown *)&Deaf.IDispatch_iface, &Refused);
    ok(hr == CONNECT_E_CANNOTCONNECT, "Advise returned 0x%08lx for a sink without IDispatch\n", hr);
    hr = IConnectionPoint_Advise(Point, (IUnknown *)&Other.IDispatch_iface, &Refused);
    ok(hr == CONNECT_E_CANNOTCONNECT, "Advise returned 0x%08lx for a sink without the interface\n", hr);
    hr = IConnectionPoint_Advise(Point, (IUnknown *)&First.IDispatch_iface, &Cookie);
    ok(hr == S_OK, "Advise returned 0x%08lx\n", hr);
    ok(Cookie != 0, "There is no cookie\n");
    ok(First.References > 1, "The sink has %ld references\n", First.References);

    Value = Raise(Dispatch, 1, &hr);
    ok(hr == S_OK && Value == 1, "Plain: 0x%08lx, %d\n", hr, Value);
    ok(First.Calls == 1 && First.Id == 1, "Plain: %u calls, id %ld\n", First.Calls, First.Id);
    ok(First.Flags == DISPATCH_METHOD, "Plain: the flags are 0x%x\n", First.Flags);
    ok(First.Count == 0 && First.Named == 0, "Plain: %u arguments, %u named\n", First.Count, First.Named);

    Value = Raise(Dispatch, 2, &hr);
    ok(hr == S_OK && Value == 2, "Values: 0x%08lx, %d\n", hr, Value);
    ok(First.Calls == 2 && First.Id == 2 && First.Count == 4, "Values: %u calls, id %ld, %u arguments\n",
       First.Calls, First.Id, First.Count);
    ok(V_VT(&First.Arguments[3]) == VT_I4 && V_I4(&First.Arguments[3]) == 7, "The number has type 0x%x\n", V_VT(&First.Arguments[3]));
    ok(V_VT(&First.Arguments[2]) == VT_BSTR && !lstrcmpW(V_BSTR(&First.Arguments[2]), L"text"),
       "The text has type 0x%x\n", V_VT(&First.Arguments[2]));
    ok(V_VT(&First.Arguments[1]) == VT_BOOL && V_BOOL(&First.Arguments[1]) == VARIANT_TRUE,
       "The flag has type 0x%x\n", V_VT(&First.Arguments[1]));
    ok(V_VT(&First.Arguments[0]) == VT_R8 && V_R8(&First.Arguments[0]) == 8.5, "The object has type 0x%x\n", V_VT(&First.Arguments[0]));

    Value = Raise(Dispatch, 5, &hr);
    ok(hr == S_OK && Value == 5, "Null values: 0x%08lx, %d\n", hr, Value);
    ok(V_VT(&First.Arguments[2]) == VT_BSTR && !SysStringLen(V_BSTR(&First.Arguments[2])), "The null text has type 0x%x\n", V_VT(&First.Arguments[2]));
    ok(V_VT(&First.Arguments[0]) == VT_EMPTY, "The null object has type 0x%x\n", V_VT(&First.Arguments[0]));

    Value = Raise(Dispatch, 3, &hr);
    ok(hr == S_OK && Value == 11, "Change: 0x%08lx, %d\n", hr, Value);
    ok(First.Id == 3, "Change: id %ld\n", First.Id);

    Value = Raise(Dispatch, 4, &hr);
    ok(hr == S_OK && Value == -1, "Extra: 0x%08lx, %d\n", hr, Value);

    First.Answer = E_FAIL;
    Raise(Dispatch, 1, &hr);
    ok(hr == DISP_E_EXCEPTION, "A failing sink: 0x%08lx\n", hr);
    First.Answer = S_OK;

    hr = IConnectionPoint_Unadvise(Point, Cookie);
    ok(hr == S_OK, "Unadvise returned 0x%08lx\n", hr);
    First.Calls = 0;
    Value = Raise(Dispatch, 1, &hr);
    ok(hr == S_OK && Value == -1, "After Unadvise: 0x%08lx, %d\n", hr, Value);
    ok(First.Calls == 0, "After Unadvise: %u calls\n", First.Calls);
    hr = IConnectionPoint_Unadvise(Point, Cookie);
    ok(hr == CONNECT_E_NOCONNECTION, "The second Unadvise returned 0x%08lx\n", hr);
}

static void CheckEvents(UINT Index, REFCLSID ClassId)
{
    BOOL Silent = !lstrcmpW(ClassNames[Index], L"Silent");
    IConnectionPointContainer *Container = NULL, *Back = NULL;
    IConnectionPoint *Point = NULL, *Points[4] = { 0 };
    IEnumConnectionPoints *Enum = NULL;
    IUnknown *Object = NULL, *Same = NULL;
    IDispatch *Dispatch = NULL;
    ULONG Count = 0, i;
    HRESULT hr;
    GUID Id;

    hr = CoCreateInstance(ClassId, NULL, CLSCTX_INPROC_SERVER, &IID_IUnknown, (void **)&Object);
    ok(hr == S_OK, "%S: CoCreateInstance returned 0x%08lx\n", ClassNames[Index], hr);
    if (FAILED(hr))
        return;
    hr = IUnknown_QueryInterface(Object, &IID_IDispatch, (void **)&Dispatch);
    ok(hr == S_OK, "%S: there is no IDispatch, 0x%08lx\n", ClassNames[Index], hr);
    hr = IUnknown_QueryInterface(Object, &IID_IConnectionPointContainer, (void **)&Container);
    ok(hr == S_OK, "%S: there is no container, 0x%08lx\n", ClassNames[Index], hr);
    if (!Dispatch || !Container)
        return;

    hr = IConnectionPointContainer_QueryInterface(Container, &IID_IUnknown, (void **)&Same);
    ok(hr == S_OK && Same == Object, "The container is another object, 0x%08lx\n", hr);
    if (Same)
        IUnknown_Release(Same);

    hr = IConnectionPointContainer_EnumConnectionPoints(Container, &Enum);
    ok(hr == S_OK, "EnumConnectionPoints returned 0x%08lx\n", hr);
    if (SUCCEEDED(hr))
    {
        hr = IEnumConnectionPoints_Next(Enum, RTL_NUMBER_OF(Points), Points, &Count);
        ok(hr == S_FALSE, "Next returned 0x%08lx\n", hr);
        ok(Count == (Silent ? 0 : 2), "There are %lu connection points\n", Count);
        for (i = 0; i < Count; i++)
        {
            hr = IConnectionPoint_GetConnectionInterface(Points[i], &Id);
            ok(hr == S_OK, "GetConnectionInterface returned 0x%08lx\n", hr);
            ok(IsEqualGUID(&Id, i ? &IID_IMore : &IID_IEvents), "Connection point %lu is another interface\n", i);
        }
        IEnumConnectionPoints_Release(Enum);
    }

    hr = IConnectionPointContainer_FindConnectionPoint(Container, &IID_IStream, &Point);
    ok(hr == CONNECT_E_NOCONNECTION, "FindConnectionPoint returned 0x%08lx for another interface\n", hr);
    ok(Point == NULL, "There is a connection point for another interface\n");

    Point = NULL;
    hr = IConnectionPointContainer_FindConnectionPoint(Container, &IID_IEvents, &Point);
    ok(hr == (Silent ? CONNECT_E_NOCONNECTION : S_OK), "FindConnectionPoint returned 0x%08lx\n", hr);
    if (SUCCEEDED(hr) && Point)
    {
        ok(Point == Points[0], "The connection point changed\n");
        hr = IConnectionPoint_GetConnectionPointContainer(Point, &Back);
        ok(hr == S_OK && Back == Container, "The connection point has another container, 0x%08lx\n", hr);
        if (Back)
            IConnectionPointContainer_Release(Back);
        CheckConnection(Dispatch, Point);
        IConnectionPoint_Release(Point);
    }

    for (i = 0; i < Count; i++)
        IConnectionPoint_Release(Points[i]);
    IConnectionPointContainer_Release(Container);
    IDispatch_Release(Dispatch);
    IUnknown_Release(Object);
}

START_TEST(ComEvents)
{
    RunComClassTest("ComEvents", Source, ClassNames, RTL_NUMBER_OF(ClassNames), CheckEvents);
}
