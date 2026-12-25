#define STANDALONE
#include <apitest.h>

extern void func_ComArray(void);
extern void func_ComClassInterface(void);
extern void func_ComClassName(void);
extern void func_ComConstructor(void);
extern void func_ComByRefArray(void);
extern void func_ComDate(void);
extern void func_ComDispatch(void);
extern void func_ComEvents(void);
extern void func_ComOptional(void);
extern void func_ComTypeLib(void);
extern void func_ComValue(void);
extern void func_CorBindToRuntimeEx(void);
extern void func_Mono(void);
extern void func_RegAsm(void);
extern void func_Runtime(void);
extern void func_VisualBasic(void);

const struct test winetest_testlist[] =
{
    { "ComArray", func_ComArray },
    { "ComClassInterface", func_ComClassInterface },
    { "ComClassName", func_ComClassName },
    { "ComConstructor", func_ComConstructor },
    { "ComByRefArray", func_ComByRefArray },
    { "ComDate", func_ComDate },
    { "ComDispatch", func_ComDispatch },
    { "ComEvents", func_ComEvents },
    { "ComOptional", func_ComOptional },
    { "ComTypeLib", func_ComTypeLib },
    { "ComValue", func_ComValue },
    { "CorBindToRuntimeEx", func_CorBindToRuntimeEx },
    { "Mono", func_Mono },
    { "RegAsm", func_RegAsm },
    { "Runtime", func_Runtime },
    { "VisualBasic", func_VisualBasic },
    { 0, 0 }
};
