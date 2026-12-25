
list(APPEND SOURCE
    ComArray.c
    ComClass.c
    ComClassInterface.c
    ComClassName.c
    ComConstructor.c
    ComByRefArray.c
    ComDate.c
    ComDispatch.c
    ComEvents.c
    ComOptional.c
    ComTypeLib.c
    ComValue.c
    CorBindToRuntimeEx.c
    Mono.c
    RegAsm.c
    Runtime.c
    testlist.c
    VisualBasic.c)

add_executable(mscoree_apitest ${SOURCE})
target_link_libraries(mscoree_apitest uuid)
set_module_type(mscoree_apitest win32cui)
add_importlibs(mscoree_apitest oleaut32 ole32 advapi32 user32 msvcrt kernel32 ntdll)
add_rostests_file(TARGET mscoree_apitest)
