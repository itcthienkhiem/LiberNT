/*
 * PROJECT:     LiberNT API tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Test IDispatch calls of .NET methods with omitted arguments
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#include "ComClass.h"

#define NO_NAME -1

typedef struct
{
    PCWSTR Method;
    PCSTR Arguments;
    LONG Named;
    HRESULT Result;
    PCWSTR Text;
} CALL;

static const char Source[] =
    "using System; using System.Reflection; using System.Runtime.InteropServices;\r\n"
    "[assembly: ComVisible(true)]\r\n"
    "public enum Color { Red = 1, Green = 2 }\r\n"
    "public class Caller {\r\n"
    "  static string Show(object value) { return value == null ? \"null\" : value is Missing ? \"missing\" : value.GetType().Name + \" \" + value; }\r\n"
    "  public string Numbers(int a, [Optional, DefaultParameterValue(5)] int b, [Optional, DefaultParameterValue(7)] int c) { return a + \" \" + b + \" \" + c; }\r\n"
    "  public string Texts([Optional, DefaultParameterValue(\"text\")] string a, [Optional] object b) { return Show(a) + \", \" + Show(b); }\r\n"
    "  public string Kinds([Optional, DefaultParameterValue(true)] bool a, [Optional, DefaultParameterValue(Color.Green)] Color b, [Optional, DefaultParameterValue(2.5)] double c) { return a + \" \" + b + \" \" + (c == 2.5); }\r\n"
    "  public string Reference([Optional, DefaultParameterValue(6)] ref int a) { string text = Show(a); a = 9; return text; }\r\n"
    "  public string Number([Optional] int a) { return Show(a); }\r\n"
    "  public string Text([Optional] string a) { return Show(a); }\r\n"
    "  public string Required(int a, int b) { return a + \" \" + b; }\r\n"
    "  public string List(int a, params object[] rest) { return a + \" \" + (rest == null ? \"null\" : rest.Length.ToString()); } }\r\n";

static const PCWSTR ClassNames[] = { L"Caller" };

static const CALL Calls[] =
{
    { L"Numbers", "1 2 3", NO_NAME, S_OK, L"1 2 3" },
    { L"Numbers", "1 2", NO_NAME, S_OK, L"1 2 7" },
    { L"Numbers", "1", NO_NAME, S_OK, L"1 5 7" },
    { L"Numbers", "", NO_NAME, E_INVALIDARG, NULL },
    { L"Numbers", "1 2 3 4", NO_NAME, DISP_E_BADPARAMCOUNT, NULL },
    { L"Numbers", "1 m 3", NO_NAME, S_OK, L"1 5 3" },
    { L"Numbers", "m 2 3", NO_NAME, E_INVALIDARG, NULL },
    { L"Numbers", "1 3", 2, S_OK, L"1 5 3" },
    { L"Numbers", "2 3", 0, S_OK, L"3 2 7" },
    { L"Numbers", "1 3", 3, DISP_E_MEMBERNOTFOUND, NULL },
    { L"Texts", "", NO_NAME, S_OK, L"String text, missing" },
    { L"Texts", "m m", NO_NAME, S_OK, L"String text, missing" },
    { L"Kinds", "", NO_NAME, S_OK, L"True Green True" },
    { L"Reference", "", NO_NAME, S_OK, L"Int32 6" },
    { L"Reference", "m", NO_NAME, S_OK, L"Int32 6" },
    { L"Number", "", NO_NAME, DISP_E_TYPEMISMATCH, NULL },
    { L"Number", "m", NO_NAME, DISP_E_TYPEMISMATCH, NULL },
    { L"Text", "", NO_NAME, DISP_E_TYPEMISMATCH, NULL },
    { L"Required", "1", NO_NAME, E_INVALIDARG, NULL },
    { L"Required", "1 2 3", NO_NAME, DISP_E_BADPARAMCOUNT, NULL },
    { L"List", "1", NO_NAME, S_OK, L"1 0" },
    { L"List", "1 2 3", NO_NAME, S_OK, L"1 2" },
};

static void CheckCall(IDispatch *Dispatch, const CALL *Call)
{
    DISPPARAMS Parameters = { NULL, NULL, 0, 0 };
    VARIANT Arguments[8], Result;
    DISPID Id = 0, Named = Call->Named;
    PWSTR Name = (PWSTR)Call->Method;
    PCSTR Text = Call->Arguments;
    UINT i;
    HRESULT hr;

    hr = IDispatch_GetIDsOfNames(Dispatch, &IID_NULL, &Name, 1, LOCALE_USER_DEFAULT, &Id);
    ok(hr == S_OK, "%S: GetIDsOfNames returned 0x%08lx\n", Name, hr);
    if (FAILED(hr))
        return;

    for (i = lstrlenA(Text) + 1; i-- != 0;)
    {
        VARIANT *Argument = &Arguments[Parameters.cArgs];

        if (!Text[i] || Text[i] == ' ')
            continue;
        V_VT(Argument) = Text[i] == 'm' ? VT_ERROR : VT_I4;
        V_I4(Argument) = Text[i] == 'm' ? DISP_E_PARAMNOTFOUND : Text[i] - '0';
        Parameters.cArgs++;
    }
    Parameters.rgvarg = Arguments;
    if (Named != NO_NAME)
    {
        Parameters.rgdispidNamedArgs = &Named;
        Parameters.cNamedArgs = 1;
    }

    VariantInit(&Result);
    hr = IDispatch_Invoke(Dispatch, Id, &IID_NULL, LOCALE_USER_DEFAULT, DISPATCH_METHOD, &Parameters, &Result, NULL, NULL);
    ok(hr == Call->Result, "%S(%s): Invoke returned 0x%08lx\n", Name, Text, hr);
    if (Call->Text)
        ok(V_VT(&Result) == VT_BSTR && !lstrcmpW(V_BSTR(&Result), Call->Text), "%S(%s): the result is %d, %S\n", Name, Text,
           V_VT(&Result), V_VT(&Result) == VT_BSTR ? V_BSTR(&Result) : L"");
    VariantClear(&Result);
}

static void CheckOptional(UINT Index, REFCLSID ClassId)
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

START_TEST(ComOptional)
{
    RunComClassTest("ComOptional", Source, ClassNames, RTL_NUMBER_OF(ClassNames), CheckOptional);
}
