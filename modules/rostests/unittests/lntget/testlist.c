#define STANDALONE
#include <apitest.h>

extern void func_CatalogLook(void);
extern void func_OperationQueue(void);
extern void func_PortableShortcut(void);
extern void func_RowButtons(void);
extern void func_ScrollClip(void);
extern void func_VersionFallback(void);

const struct test winetest_testlist[] =
{
    { "CatalogLook", func_CatalogLook },
    { "OperationQueue", func_OperationQueue },
    { "PortableShortcut", func_PortableShortcut },
    { "RowButtons", func_RowButtons },
    { "ScrollClip", func_ScrollClip },
    { "VersionFallback", func_VersionFallback },
    { 0, 0 }
};
