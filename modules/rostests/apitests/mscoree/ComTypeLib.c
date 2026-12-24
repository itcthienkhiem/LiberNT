/*
 * PROJECT:     LiberNT API tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Test the Marshal methods that describe the type library of an assembly
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#include "ComClass.h"

static const char Source[] =
    "using System; using System.Reflection; using System.Runtime.InteropServices; using CT = System.Runtime.InteropServices.ComTypes;\r\n"
    "[assembly: ComVisible(true)] [assembly: AssemblyVersion(\"1.2.3.4\")]\r\n"
    "public class Reader {\r\n"
    "  [DllImport(\"oleaut32\", CharSet = CharSet.Unicode, PreserveSig = false)] static extern void LoadTypeLibEx(string file, int kind, out CT.ITypeLib library);\r\n"
    "  static CT.ITypeLib Library() { CT.ITypeLib library; LoadTypeLibEx(\"stdole2.tlb\", 2, out library); return library; }\r\n"
    "  static string Version(Assembly assembly) { int major, minor; Marshal.GetTypeLibVersionForAssembly(assembly, out major, out minor); return major + \".\" + minor; }\r\n"
    "  static string Try(Func<object> action) { try { return Convert.ToString(action()); } catch (Exception e) { return e.GetType().Name; } }\r\n"
    "  public string OwnGuid() { return Try(() => Marshal.GetTypeLibGuidForAssembly(typeof(Reader).Assembly)); }\r\n"
    "  public string OwnVersion() { return Try(() => Version(typeof(Reader).Assembly)); }\r\n"
    "  public string CoreGuid() { return Try(() => Marshal.GetTypeLibGuidForAssembly(typeof(object).Assembly)); }\r\n"
    "  public string CoreVersion() { return Try(() => Version(typeof(object).Assembly)); }\r\n"
    "  public string NullGuid() { return Try(() => Marshal.GetTypeLibGuidForAssembly(null)); }\r\n"
    "  public string NullVersion() { return Try(() => Version(null)); }\r\n"
    "  public string LibraryGuid() { return Try(() => Marshal.GetTypeLibGuid(Library())); }\r\n"
    "  public string LibraryLcid() { return Try(() => Marshal.GetTypeLibLcid(Library())); }\r\n"
    "  public string LibraryName() { return Try(() => Marshal.GetTypeLibName(Library())); }\r\n"
    "  public string NullLibraryName() { return Try(() => Marshal.GetTypeLibName((CT.ITypeLib)null)); }\r\n"
    "}\r\n";

static const PCWSTR ClassNames[] = { L"Reader" };

static const struct
{
    PCWSTR Method;
    PCWSTR Text;
} Calls[] =
{
    { L"OwnGuid", L"5ed85d14-ff7a-357c-9d8f-5fe187b83e64" },
    { L"OwnVersion", L"1.2" },
    { L"CoreGuid", L"bed7f4ea-1a96-11d2-8f08-00a0c9a6186d" },
    { L"CoreVersion", L"2.4" },
    { L"NullGuid", L"ArgumentNullException" },
    { L"NullVersion", L"ArgumentNullException" },
    { L"LibraryGuid", L"00020430-0000-0000-c000-000000000046" },
    { L"LibraryLcid", L"0" },
    { L"LibraryName", L"stdole" },
    { L"NullLibraryName", L"ArgumentNullException" },
};

static void CheckReader(UINT Index, REFCLSID ClassId)
{
    DISPPARAMS Parameters = { NULL, NULL, 0, 0 };
    IDispatch *Dispatch = NULL;
    VARIANT Result;
    DISPID Id;
    HRESULT hr;
    UINT i;

    hr = CoCreateInstance(ClassId, NULL, CLSCTX_INPROC_SERVER, &IID_IDispatch, (void **)&Dispatch);
    ok(hr == S_OK, "%S: CoCreateInstance returned 0x%08lx\n", ClassNames[Index], hr);
    if (FAILED(hr))
        return;
    for (i = 0; i < RTL_NUMBER_OF(Calls); i++)
    {
        PWSTR Name = (PWSTR)Calls[i].Method;

        Id = DISPID_UNKNOWN;
        hr = IDispatch_GetIDsOfNames(Dispatch, &IID_NULL, &Name, 1, LOCALE_USER_DEFAULT, &Id);
        ok(hr == S_OK, "%S: GetIDsOfNames returned 0x%08lx\n", Name, hr);
        VariantInit(&Result);
        hr = IDispatch_Invoke(Dispatch, Id, &IID_NULL, LOCALE_USER_DEFAULT, DISPATCH_METHOD, &Parameters, &Result, NULL, NULL);
        ok(hr == S_OK, "%S: Invoke returned 0x%08lx\n", Name, hr);
        ok(V_VT(&Result) == VT_BSTR, "%S: the result has type %d\n", Name, V_VT(&Result));
        if (V_VT(&Result) == VT_BSTR)
            ok(!lstrcmpW(V_BSTR(&Result), Calls[i].Text), "%S: the result is %S\n", Name, V_BSTR(&Result));
        VariantClear(&Result);
    }
    IDispatch_Release(Dispatch);
}

START_TEST(ComTypeLib)
{
    RunComClassTest("ComTypeLib", Source, ClassNames, RTL_NUMBER_OF(ClassNames), CheckReader);
}
