/*
 * PROJECT:     LiberNT API tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Test the Microsoft.VisualBasic runtime helpers compiled programs call
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#include "ComClass.h"

typedef struct
{
    PCWSTR Method;
    PCWSTR Text;
} CALL;

static const char Source[] =
    "using System; using System.Runtime.InteropServices;\r\n"
    "using Microsoft.VisualBasic; using Microsoft.VisualBasic.CompilerServices;\r\n"
    "[assembly: ComVisible(true)]\r\n"
    "[ComVisible(false)] public struct Small { public int a; public short b; public byte c; }\r\n"
    "[ComVisible(false)] public struct Wide { public byte a; public long b; public double c; public Small d; }\r\n"
    "[ComVisible(false)] public struct Mixed { public bool a; public char b; public decimal c; public DateTime d; public float e; }\r\n"
    "[ComVisible(false)] public struct Named { public int a; public string b; }\r\n"
    "[ComVisible(false)] public struct Handles { public IntPtr a; public int b; }\r\n"
    "[ComVisible(false)] public struct Lists { public byte[] a; public int b; }\r\n"
    "[ComVisible(false)] public struct Hidden { int a; short b; public Hidden(int x) { a = x; b = 1; } public int Sum() { return a + b; } }\r\n"
    "[ComVisible(false)] public struct Fixed { [VBFixedString(10)] public string a; [VBFixedArray(4)] public int[] b; [VBFixedArray(1, 2)] public short[,] c; }\r\n"
    "[ComVisible(false)] public delegate int Native(IntPtr handle, uint flags, ref Small data, ref IntPtr result);\r\n"
    "[ComVisible(false)] public delegate int Plain(int a, ref int b);\r\n"
    "[ClassInterface(ClassInterfaceType.AutoDispatch)] public class Basic {\r\n"
    "  static int Run(IntPtr handle, uint flags, ref Small data, ref IntPtr result) { result = new IntPtr(handle.ToInt64() + flags + data.a); data.a = 9; return 3; }\r\n"
    "  static int RunPlain(int a, ref int b) { b += a; return b; }\r\n"
    "  static string Try(Func<object> call) {\r\n"
    "    try { object result = call(); return result == null ? \"null\" : result.GetType().Name + \" \" + result; }\r\n"
    "    catch (Exception e) { return e.GetType().Name; } }\r\n"
    "  public string LenSmall() { return Try(delegate { return Strings.Len((object)new Small()); }); }\r\n"
    "  public string LenWide() { return Try(delegate { return Strings.Len((object)new Wide()); }); }\r\n"
    "  public string LenMixed() { return Try(delegate { return Strings.Len((object)new Mixed()); }); }\r\n"
    "  public string LenNamed() { Named x = new Named(); x.b = \"abc\"; return Try(delegate { return Strings.Len((object)x); }); }\r\n"
    "  public string LenUnnamed() { return Try(delegate { return Strings.Len((object)new Named()); }); }\r\n"
    "  public string LenHandles() { return Try(delegate { return Strings.Len((object)new Handles()); }); }\r\n"
    "  public string LenLists() { Lists x = new Lists(); x.a = new byte[5]; return Try(delegate { return Strings.Len((object)x); }); }\r\n"
    "  public string LenHidden() { return Try(delegate { return Strings.Len((object)new Hidden(1)); }); }\r\n"
    "  public string LenFixed() { return Try(delegate { return Strings.Len((object)new Fixed()); }); }\r\n"
    "  public string LenClass() { return Try(delegate { return Strings.Len(new object()); }); }\r\n"
    "  public string LenArray() { return Try(delegate { return Strings.Len(new byte[5]); }); }\r\n"
    "  public string LenChars() { return Try(delegate { return Strings.Len((object)new char[] { 'a', 'b' }); }); }\r\n"
    "  public string LenDecimal() { return Try(delegate { return Strings.Len((object)1.5m); }); }\r\n"
    "  public string LateHandle() { Small data = new Small(); data.a = 4; object[] a = { 1, 2, data, 0 }; bool[] back = { true, true, true, true };\r\n"
    "    string text = Try(delegate { return NewLateBinding.LateGet(new Native(Run), null, \"invoke\", a, null, null, back); });\r\n"
    "    return text + \", \" + a[3].GetType().Name + \" \" + a[3] + \", \" + ((Small)a[2]).a + \", \" + back[0] + \" \" + back[2] + \" \" + back[3]; }\r\n"
    "  public string LatePlain() { object[] a = { 1, 2 }; bool[] back = { true, true };\r\n"
    "    string text = Try(delegate { return NewLateBinding.LateGet(new Plain(RunPlain), null, \"Invoke\", a, null, null, back); });\r\n"
    "    return text + \", \" + a[1] + \", \" + back[0] + \" \" + back[1]; }\r\n"
    "  public string ChangeHandle() { return Try(delegate { return Conversions.ChangeType(new IntPtr(5), typeof(int)); }); }\r\n"
    "  public string ChangeNumber() { return Try(delegate { return Conversions.ChangeType(5, typeof(IntPtr)); }); }\r\n"
    "  public string ChangeText() { return Try(delegate { return Conversions.ChangeType(\"5\", typeof(int)); }); }\r\n"
    "  public string ChangeNothing() { return Try(delegate { return Conversions.ChangeType(null, typeof(int)); }); }\r\n"
    "  public string ChangeEnum() { return Try(delegate { return Conversions.ChangeType(1, typeof(DayOfWeek)); }); }\r\n"
    "  public string ChangeWrong() { return Try(delegate { return Conversions.ChangeType(new object(), typeof(IntPtr)); }); }\r\n"
    "  public string GenericText() { return Try(delegate { return Conversions.ToGenericParameter<int>(\"5\"); }); }\r\n"
    "  public string GenericNothing() { return Try(delegate { return Conversions.ToGenericParameter<int>(null); }); }\r\n"
    "  public string GenericHandle() { return Try(delegate { return Conversions.ToGenericParameter<IntPtr>(5); }); }\r\n"
    "  public string Toggles() { return Try(delegate {\r\n"
    "    Microsoft.VisualBasic.Devices.Keyboard keys = new Microsoft.VisualBasic.Devices.Keyboard();\r\n"
    "    return keys.CapsLock + \" \" + keys.NumLock + \" \" + keys.ScrollLock; }); }\r\n"
    "  [DllImport(\"kernel32\", CharSet = CharSet.Unicode, EntryPoint = \"lstrcpynW\")] static extern IntPtr CopyWide("
    "[MarshalAs(UnmanagedType.VBByRefStr)] ref string to, string from, int count);\r\n"
    "  [DllImport(\"kernel32\", CharSet = CharSet.Auto, EntryPoint = \"lstrcpyn\")] static extern IntPtr CopyAuto("
    "[MarshalAs(UnmanagedType.VBByRefStr)] ref string to, string from, int count);\r\n"
    "  static string Codes(string s) { string r = s.Length.ToString(); foreach (char c in s) r += \" \" + ((int)c).ToString(\"x\"); return r; }\r\n"
    "  public string ByRefWide() { return Try(delegate { string s = new string(' ', 6); CopyWide(ref s, \"a\\u00e9\\u0111\", 6); return Codes(s); }); }\r\n"
    "  public string ByRefAuto() { return Try(delegate { string s = new string(' ', 6); CopyAuto(ref s, \"a\\u00e9\\u0111\", 6); return Codes(s); }); }\r\n"
    "  public string ByRefLong() { return Try(delegate { string s = new string(' ', 255); CopyAuto(ref s, new string('x', 200), 255);\r\n"
    "    return s.Length + \" \" + (s == new string('x', 200) + \"\\0\" + new string(' ', 54)); }); } }\r\n";

static const PCWSTR ClassNames[] = { L"Basic" };

static const CALL Calls[] =
{
    { L"LenSmall", L"Int32 7" },
    { L"LenWide", L"Int32 24" },
    { L"LenMixed", L"Int32 32" },
    { L"LenNamed", L"Int32 8" },
    { L"LenUnnamed", L"Int32 8" },
    { L"LenHandles", L"ArgumentException" },
    { L"LenLists", L"Int32 8" },
    { L"LenHidden", L"Int32 0" },
    { L"LenFixed", L"Int32 42" },
    { L"LenClass", L"InvalidCastException" },
    { L"LenArray", L"InvalidCastException" },
    { L"LenChars", L"Int32 2" },
    { L"LenDecimal", L"Int32 16" },
    { L"LateHandle", L"Int32 3, IntPtr 7, 9, False True True" },
    { L"LatePlain", L"Int32 3, 3, False True" },
    { L"ChangeHandle", L"Int32 5" },
    { L"ChangeNumber", L"IntPtr 5" },
    { L"ChangeText", L"Int32 5" },
    { L"ChangeNothing", L"Int32 0" },
    { L"ChangeEnum", L"DayOfWeek Monday" },
    { L"ChangeWrong", L"InvalidCastException" },
    { L"GenericText", L"Int32 5" },
    { L"GenericNothing", L"Int32 0" },
    { L"GenericHandle", L"InvalidCastException" },
    { L"ByRefWide", L"String 6 61 e9 111 0 20 20" },
    { L"ByRefAuto", L"String 6 61 e9 111 0 20 20" },
    { L"ByRefLong", L"String 255 True" },
};

static const struct
{
    BYTE Caps;
    BYTE Num;
    BYTE Scroll;
    PCWSTR Text;
} Toggles[] =
{
    { 0, 0, 0, L"String False False False" },
    { 1, 0, 0, L"String True False False" },
    { 0, 1, 0, L"String False True False" },
    { 0, 0, 1, L"String False False True" },
};

static void CheckToggles(IDispatch *Dispatch)
{
    DISPPARAMS Parameters = { NULL, NULL, 0, 0 };
    PWSTR Name = (PWSTR)L"Toggles";
    BYTE Saved[256], State[256];
    VARIANT Result;
    DISPID Id = 0;
    HRESULT hr;
    UINT i;

    hr = IDispatch_GetIDsOfNames(Dispatch, &IID_NULL, &Name, 1, LOCALE_USER_DEFAULT, &Id);
    ok(hr == S_OK, "%S: GetIDsOfNames returned 0x%08lx\n", Name, hr);
    ok(GetKeyboardState(Saved), "GetKeyboardState failed with %lu\n", GetLastError());
    for (i = 0; i < RTL_NUMBER_OF(Toggles); i++)
    {
        CopyMemory(State, Saved, sizeof(State));
        State[VK_CAPITAL] = Toggles[i].Caps;
        State[VK_NUMLOCK] = Toggles[i].Num;
        State[VK_SCROLL] = Toggles[i].Scroll;
        ok(SetKeyboardState(State), "SetKeyboardState failed with %lu\n", GetLastError());
        VariantInit(&Result);
        hr = IDispatch_Invoke(Dispatch, Id, &IID_NULL, LOCALE_USER_DEFAULT, DISPATCH_METHOD, &Parameters, &Result, NULL, NULL);
        ok(hr == S_OK, "%S: Invoke returned 0x%08lx\n", Name, hr);
        ok(V_VT(&Result) == VT_BSTR && !lstrcmpW(V_BSTR(&Result), Toggles[i].Text), "%S %u: the result is \"%S\"\n", Name, i,
           V_VT(&Result) == VT_BSTR ? V_BSTR(&Result) : L"");
        VariantClear(&Result);
    }
    ok(SetKeyboardState(Saved), "SetKeyboardState failed with %lu\n", GetLastError());
}

static void CheckBasic(UINT Index, REFCLSID ClassId)
{
    DISPPARAMS Parameters = { NULL, NULL, 0, 0 };
    IDispatch *Dispatch = NULL;
    VARIANT Result;
    PWSTR Name;
    DISPID Id;
    HRESULT hr;
    UINT i;

    hr = CoCreateInstance(ClassId, NULL, CLSCTX_INPROC_SERVER, &IID_IDispatch, (void **)&Dispatch);
    ok(hr == S_OK, "%S: CoCreateInstance returned 0x%08lx\n", ClassNames[Index], hr);
    if (FAILED(hr))
        return;
    for (i = 0; i < RTL_NUMBER_OF(Calls); i++)
    {
        Name = (PWSTR)Calls[i].Method;
        Id = 0;
        VariantInit(&Result);
        hr = IDispatch_GetIDsOfNames(Dispatch, &IID_NULL, &Name, 1, LOCALE_USER_DEFAULT, &Id);
        ok(hr == S_OK, "%S: GetIDsOfNames returned 0x%08lx\n", Name, hr);
        hr = IDispatch_Invoke(Dispatch, Id, &IID_NULL, LOCALE_USER_DEFAULT, DISPATCH_METHOD, &Parameters, &Result, NULL, NULL);
        ok(hr == S_OK, "%S: Invoke returned 0x%08lx\n", Name, hr);
        ok(V_VT(&Result) == VT_BSTR && !lstrcmpW(V_BSTR(&Result), Calls[i].Text), "%S: the result is \"%S\"\n", Name,
           V_VT(&Result) == VT_BSTR ? V_BSTR(&Result) : L"");
        VariantClear(&Result);
    }
    CheckToggles(Dispatch);
    IDispatch_Release(Dispatch);
}

START_TEST(VisualBasic)
{
    RunComClassTest("VisualBasic", Source, ClassNames, RTL_NUMBER_OF(ClassNames), CheckBasic);
}
