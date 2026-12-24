/*
 * PROJECT:     LiberNT unit tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Tests lntget choosing a package version that can be installed on this system
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#include <apitest.h>

#include "manifest.hpp"

using namespace lntget;

static Status Load(const std::string &version, Manifest &manifest)
{
    InstallerEntry installer;

    installer.type = "portable";
    installer.url = "https://example.invalid/app.exe";
    installer.sha256 = std::string(64, 'a');
    installer.architecture = version == "4.6.250531" ? "arm64" : "x64";
    manifest = Manifest();
    manifest.version = version;
    manifest.installers.push_back(installer);
    return Status::Ok();
}

static void Check(const char *installed, MachineArchitecture machine, const char *expected, int line, bool newerOnly = false)
{
    const std::vector<std::string> versions = {"4.3.200929", "4.6.250531", "4.6.230919", "4.5.230808"};
    std::string version;
    Manifest manifest;
    SelectionOptions options;
    options.newerOnly = newerOnly;
    const Status status = SelectCompatibleVersion(versions, "4.6.250531", installed, options,
                                                  machine, Load, version, manifest);

    ok(!!status, "line %d: failed with %lu\n", line, status.code);
    ok(version == expected, "line %d: version %s, expected %s\n", line, version.c_str(), expected);
    ok(manifest.version == expected, "line %d: manifest %s, expected %s\n", line, manifest.version.c_str(), expected);
}

START_TEST(VersionFallback)
{
    Check("", MachineArchitecture::Arm64, "4.6.250531", __LINE__);
    Check("", MachineArchitecture::X64, "4.6.230919", __LINE__);
    Check("4.5.230808", MachineArchitecture::X64, "4.6.230919", __LINE__);
    Check("4.6.230919", MachineArchitecture::X64, "4.6.230919", __LINE__);
    Check("4.6.230919", MachineArchitecture::X64, "4.6.250531", __LINE__, true);
    Check("4.6.240000", MachineArchitecture::X64, "4.6.250531", __LINE__);
    Check("", MachineArchitecture::X86, "4.6.250531", __LINE__);
}
