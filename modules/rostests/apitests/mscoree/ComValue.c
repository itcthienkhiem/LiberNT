/*
 * PROJECT:     LiberNT API tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Test the values IDispatch calls of .NET methods take and return
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#include "ComClass.h"

typedef struct
{
    PCWSTR Method;
    VARTYPE ArgumentType;
    LONG Argument;
    HRESULT Result;
    VARTYPE Type;
    PCWSTR Text;
} CALL;

static const char Source[] =
    "using System; using System.Drawing; using System.Runtime.InteropServices;\r\n"
    "[assembly: ComVisible(true)]\r\n"
    "public enum Size : short { Big = 3 }\r\n"
    "public enum Wide : long { Big = 3 }\r\n"
    "public class Values {\r\n"
    "  static string Show(object value) { return value == null ? \"null\" : value.GetType().Name + \" \" + value; }\r\n"
    "  public sbyte GetSByte() { return -2; }\r\n"
    "  public byte GetByte() { return 200; }\r\n"
    "  public short GetInt16() { return -300; }\r\n"
    "  public ushort GetUInt16() { return 40000; }\r\n"
    "  public int GetInt32() { return -5; }\r\n"
    "  public uint GetUInt32() { return 5; }\r\n"
    "  public long GetInt64() { return -5; }\r\n"
    "  public ulong GetUInt64() { return 5; }\r\n"
    "  public float GetSingle() { return 2; }\r\n"
    "  public double GetDouble() { return 2; }\r\n"
    "  public bool GetBoolean() { return true; }\r\n"
    "  public char GetChar() { return 'A'; }\r\n"
    "  public string GetText() { return \"text\"; }\r\n"
    "  public decimal GetDecimal() { return 7; }\r\n"
    "  public DateTime GetDate() { return new DateTime(1900, 1, 1); }\r\n"
    "  public IntPtr GetHandle() { return new IntPtr(-5); }\r\n"
    "  public UIntPtr GetUHandle() { return new UIntPtr(5); }\r\n"
    "  public Size GetEnum() { return Size.Big; }\r\n"
    "  public Wide GetWideEnum() { return Wide.Big; }\r\n"
    "  public Color GetColor() { return Color.FromArgb(1, 2, 3); }\r\n"
    "  public Color GetSystemColor() { return SystemColors.Window; }\r\n"
    "  public object GetBoxedHandle() { return new IntPtr(-5); }\r\n"
    "  public object GetBoxedUHandle() { return new UIntPtr(5); }\r\n"
    "  public object GetBoxedEnum() { return Size.Big; }\r\n"
    "  public object GetBoxedChar() { return 'A'; }\r\n"
    "  public object GetBoxedColor() { return Color.FromArgb(1, 2, 3); }\r\n"
    "  public object GetBoxedDecimal() { return 7m; }\r\n"
    "  public object GetNull() { return DBNull.Value; }\r\n"
    "  public object GetMissing() { return System.Reflection.Missing.Value; }\r\n"
    "  public object GetCurrency() { return new CurrencyWrapper(3m); }\r\n"
    "  public object GetError() { return new ErrorWrapper(7); }\r\n"
    "  public string PutHandle(IntPtr value) { return Show(value); }\r\n"
    "  public string PutUHandle(UIntPtr value) { return Show(value); }\r\n"
    "  public string PutEnum(Size value) { return Show(value); }\r\n"
    "  public string PutColor(Color value) { return value.R + \" \" + value.G + \" \" + value.B; }\r\n"
    "  public string PutSystemColor(Color value) { return value.Name; }\r\n"
    "  public string PutChar(char value) { return Show((int)value); }\r\n"
    "  public string PutByte(byte value) { return Show(value); }\r\n"
    "  public string PutInt64(long value) { return Show(value); }\r\n"
    "  public string PutBoolean(bool value) { return Show(value); }\r\n"
    "  public string PutText(string value) { return Show(value); }\r\n"
    "  public string PutDecimal(decimal value) { return Show(value); }\r\n"
    "  public string PutObject(object value) { return Show(value); } }\r\n";

static const PCWSTR ClassNames[] = { L"Values" };

static const CALL Calls[] =
{
    { L"GetSByte", VT_ILLEGAL, 0, S_OK, VT_I1, L"-2" },
    { L"GetByte", VT_ILLEGAL, 0, S_OK, VT_UI1, L"200" },
    { L"GetInt16", VT_ILLEGAL, 0, S_OK, VT_I2, L"-300" },
    { L"GetUInt16", VT_ILLEGAL, 0, S_OK, VT_UI2, L"40000" },
    { L"GetInt32", VT_ILLEGAL, 0, S_OK, VT_I4, L"-5" },
    { L"GetUInt32", VT_ILLEGAL, 0, S_OK, VT_UI4, L"5" },
    { L"GetInt64", VT_ILLEGAL, 0, S_OK, VT_I8, L"-5" },
    { L"GetUInt64", VT_ILLEGAL, 0, S_OK, VT_UI8, L"5" },
    { L"GetSingle", VT_ILLEGAL, 0, S_OK, VT_R4, L"2" },
    { L"GetDouble", VT_ILLEGAL, 0, S_OK, VT_R8, L"2" },
    { L"GetBoolean", VT_ILLEGAL, 0, S_OK, VT_BOOL, L"-1" },
    { L"GetChar", VT_ILLEGAL, 0, S_OK, VT_UI2, L"65" },
    { L"GetText", VT_ILLEGAL, 0, S_OK, VT_BSTR, L"text" },
    { L"GetDecimal", VT_ILLEGAL, 0, S_OK, VT_DECIMAL, L"7" },
    { L"GetDate", VT_ILLEGAL, 0, S_OK, VT_DATE, L"1/1/1900" },
    { L"GetHandle", VT_ILLEGAL, 0, S_OK, VT_INT, L"-5" },
    { L"GetUHandle", VT_ILLEGAL, 0, S_OK, VT_UINT, L"5" },
    { L"GetEnum", VT_ILLEGAL, 0, S_OK, VT_I2, L"3" },
    { L"GetWideEnum", VT_ILLEGAL, 0, S_OK, VT_I8, L"3" },
    { L"GetColor", VT_ILLEGAL, 0, S_OK, VT_UI4, L"197121" },
    { L"GetSystemColor", VT_ILLEGAL, 0, S_OK, VT_UI4, L"2147483653" },
    { L"GetBoxedHandle", VT_ILLEGAL, 0, S_OK, VT_INT, L"-5" },
    { L"GetBoxedUHandle", VT_ILLEGAL, 0, S_OK, VT_UINT, L"5" },
    { L"GetBoxedEnum", VT_ILLEGAL, 0, S_OK, VT_I2, L"3" },
    { L"GetBoxedChar", VT_ILLEGAL, 0, S_OK, VT_UI2, L"65" },
    { L"GetBoxedColor", VT_ILLEGAL, 0, S_OK, VT_UI4, L"197121" },
    { L"GetBoxedDecimal", VT_ILLEGAL, 0, S_OK, VT_DECIMAL, L"7" },
    { L"GetNull", VT_ILLEGAL, 0, S_OK, VT_NULL, NULL },
    { L"GetMissing", VT_ILLEGAL, 0, S_OK, VT_ERROR, NULL },
    { L"GetCurrency", VT_ILLEGAL, 0, S_OK, VT_CY, L"3" },
    { L"GetError", VT_ILLEGAL, 0, S_OK, VT_ERROR, NULL },
    { L"PutHandle", VT_I4, 5, E_NOINTERFACE, VT_EMPTY, NULL },
    { L"PutUHandle", VT_I4, 5, E_NOINTERFACE, VT_EMPTY, NULL },
    { L"PutEnum", VT_I2, 5, S_OK, VT_BSTR, L"Size 5" },
    { L"PutEnum", VT_I4, 5, S_OK, VT_BSTR, L"Size 5" },
    { L"PutEnum", VT_UI4, 5, S_OK, VT_BSTR, L"Size 5" },
    { L"PutEnum", VT_BSTR, 5, E_NOINTERFACE, VT_EMPTY, NULL },
    { L"PutEnum", VT_R8, 5, S_OK, VT_BSTR, L"Size 5" },
    { L"PutEnum", VT_I8, 5, S_OK, VT_BSTR, L"Size 5" },
    { L"PutColor", VT_I2, 5, E_INVALIDARG, VT_EMPTY, NULL },
    { L"PutColor", VT_I4, 5, S_OK, VT_BSTR, L"5 0 0" },
    { L"PutColor", VT_UI4, 5, S_OK, VT_BSTR, L"5 0 0" },
    { L"PutColor", VT_BSTR, 5, E_INVALIDARG, VT_EMPTY, NULL },
    { L"PutColor", VT_R8, 5, E_INVALIDARG, VT_EMPTY, NULL },
    { L"PutColor", VT_I8, 5, E_INVALIDARG, VT_EMPTY, NULL },
    { L"PutChar", VT_I2, 5, S_OK, VT_BSTR, L"Int32 5" },
    { L"PutChar", VT_I4, 5, S_OK, VT_BSTR, L"Int32 5" },
    { L"PutChar", VT_UI4, 5, S_OK, VT_BSTR, L"Int32 5" },
    { L"PutChar", VT_BSTR, 5, S_OK, VT_BSTR, L"Int32 5" },
    { L"PutChar", VT_R8, 5, S_OK, VT_BSTR, L"Int32 5" },
    { L"PutChar", VT_I8, 5, S_OK, VT_BSTR, L"Int32 5" },
    { L"PutByte", VT_I2, 5, S_OK, VT_BSTR, L"Byte 5" },
    { L"PutByte", VT_I4, 5, S_OK, VT_BSTR, L"Byte 5" },
    { L"PutByte", VT_UI4, 5, S_OK, VT_BSTR, L"Byte 5" },
    { L"PutByte", VT_BSTR, 5, S_OK, VT_BSTR, L"Byte 5" },
    { L"PutByte", VT_R8, 5, S_OK, VT_BSTR, L"Byte 5" },
    { L"PutByte", VT_I8, 5, S_OK, VT_BSTR, L"Byte 5" },
    { L"PutInt64", VT_I2, 5, S_OK, VT_BSTR, L"Int64 5" },
    { L"PutInt64", VT_I4, 5, S_OK, VT_BSTR, L"Int64 5" },
    { L"PutInt64", VT_UI4, 5, S_OK, VT_BSTR, L"Int64 5" },
    { L"PutInt64", VT_BSTR, 5, S_OK, VT_BSTR, L"Int64 5" },
    { L"PutInt64", VT_R8, 5, S_OK, VT_BSTR, L"Int64 5" },
    { L"PutInt64", VT_I8, 5, S_OK, VT_BSTR, L"Int64 5" },
    { L"PutBoolean", VT_I2, 5, S_OK, VT_BSTR, L"Boolean True" },
    { L"PutBoolean", VT_I4, 5, S_OK, VT_BSTR, L"Boolean True" },
    { L"PutBoolean", VT_UI4, 5, S_OK, VT_BSTR, L"Boolean True" },
    { L"PutBoolean", VT_BSTR, 5, S_OK, VT_BSTR, L"Boolean True" },
    { L"PutBoolean", VT_R8, 5, S_OK, VT_BSTR, L"Boolean True" },
    { L"PutBoolean", VT_I8, 5, S_OK, VT_BSTR, L"Boolean True" },
    { L"PutText", VT_I2, 5, S_OK, VT_BSTR, L"String 5" },
    { L"PutText", VT_I4, 5, S_OK, VT_BSTR, L"String 5" },
    { L"PutText", VT_UI4, 5, S_OK, VT_BSTR, L"String 5" },
    { L"PutText", VT_BSTR, 5, S_OK, VT_BSTR, L"String 5" },
    { L"PutText", VT_R8, 5, S_OK, VT_BSTR, L"String 5" },
    { L"PutText", VT_I8, 5, S_OK, VT_BSTR, L"String 5" },
    { L"PutDecimal", VT_I2, 5, S_OK, VT_BSTR, L"Decimal 5" },
    { L"PutDecimal", VT_I4, 5, S_OK, VT_BSTR, L"Decimal 5" },
    { L"PutDecimal", VT_UI4, 5, S_OK, VT_BSTR, L"Decimal 5" },
    { L"PutDecimal", VT_BSTR, 5, S_OK, VT_BSTR, L"Decimal 5" },
    { L"PutDecimal", VT_R8, 5, S_OK, VT_BSTR, L"Decimal 5" },
    { L"PutDecimal", VT_I8, 5, S_OK, VT_BSTR, L"Decimal 5" },
    { L"PutObject", VT_I2, 5, S_OK, VT_BSTR, L"Int16 5" },
    { L"PutObject", VT_I4, 5, S_OK, VT_BSTR, L"Int32 5" },
    { L"PutObject", VT_UI4, 5, S_OK, VT_BSTR, L"UInt32 5" },
    { L"PutObject", VT_BSTR, 5, S_OK, VT_BSTR, L"String 5" },
    { L"PutObject", VT_R8, 5, S_OK, VT_BSTR, L"Double 5" },
    { L"PutObject", VT_I8, 5, S_OK, VT_BSTR, L"Int64 5" },
    { L"PutColor", VT_I4, 197121, S_OK, VT_BSTR, L"1 2 3" },
    { L"PutColor", VT_INT, 5, E_INVALIDARG, VT_EMPTY, NULL },
    { L"PutColor", VT_UINT, 5, E_INVALIDARG, VT_EMPTY, NULL },
    { L"PutSystemColor", VT_I4, (LONG)0x80000005, S_OK, VT_BSTR, L"Window" },
    { L"PutSystemColor", VT_I4, 0xff, S_OK, VT_BSTR, L"Red" },
    { L"PutChar", VT_BOOL, 5, S_OK, VT_BSTR, L"Int32 65535" },
    { L"PutHandle", VT_INT, -5, E_NOINTERFACE, VT_EMPTY, NULL },
    { L"PutBoolean", VT_BOOL, -1, S_OK, VT_BSTR, L"Boolean True" },
};

static void CheckCall(IDispatch *Dispatch, const CALL *Call)
{
    DISPPARAMS Parameters = { NULL, NULL, 0, 0 };
    PWSTR Name = (PWSTR)Call->Method;
    VARIANT Argument, Result, Text;
    DISPID Id = 0;
    HRESULT hr;

    hr = IDispatch_GetIDsOfNames(Dispatch, &IID_NULL, &Name, 1, LOCALE_USER_DEFAULT, &Id);
    ok(hr == S_OK, "%S: GetIDsOfNames returned 0x%08lx\n", Name, hr);

    VariantInit(&Argument);
    if (Call->ArgumentType != VT_ILLEGAL)
    {
        V_VT(&Argument) = VT_I4;
        V_I4(&Argument) = Call->Argument;
        hr = VariantChangeType(&Argument, &Argument, 0, Call->ArgumentType);
        ok(hr == S_OK, "%S: VariantChangeType returned 0x%08lx\n", Name, hr);
        Parameters.rgvarg = &Argument;
        Parameters.cArgs = 1;
    }

    VariantInit(&Result);
    VariantInit(&Text);
    hr = IDispatch_Invoke(Dispatch, Id, &IID_NULL, LOCALE_USER_DEFAULT, DISPATCH_METHOD, &Parameters, &Result, NULL, NULL);
    ok(hr == Call->Result, "%S(%d): Invoke returned 0x%08lx\n", Name, Call->ArgumentType, hr);
    ok(V_VT(&Result) == Call->Type, "%S(%d): the result has type %d\n", Name, Call->ArgumentType, V_VT(&Result));
    if (Call->Text)
    {
        hr = VariantChangeTypeEx(&Text, &Result, MAKELCID(MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US), SORT_DEFAULT), 0, VT_BSTR);
        ok(hr == S_OK && !lstrcmpW(V_BSTR(&Text), Call->Text), "%S(%d): the result is %S, 0x%08lx\n", Name, Call->ArgumentType,
           hr == S_OK ? V_BSTR(&Text) : L"", hr);
    }
    VariantClear(&Text);
    VariantClear(&Result);
    VariantClear(&Argument);
}

static void CheckValues(UINT Index, REFCLSID ClassId)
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

START_TEST(ComValue)
{
    RunComClassTest("ComValue", Source, ClassNames, RTL_NUMBER_OF(ClassNames), CheckValues);
}
