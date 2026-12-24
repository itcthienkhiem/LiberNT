/*
 * PROJECT:     ReactOS package manager
 * LICENSE:     GPL-3.0-or-later (https://spdx.org/licenses/GPL-3.0-or-later)
 * PURPOSE:     WinGet YAML manifest reader and installer selection
 * COPYRIGHT:   Copyright 2026 Ahmed Arif
 */

#pragma once

#include "model.hpp"

#include <functional>

namespace lntget
{

Status ParseInstallerManifest(const std::string &yaml, Manifest &manifest);
Status ParseLocaleManifest(const std::string &yaml, PackageDetails &details);
MachineArchitecture CurrentMachineArchitecture();
std::string ArchitectureName(MachineArchitecture architecture);
Status SelectInstaller(const Manifest &manifest, const SelectionOptions &options, InstallerEntry &installer);
using ManifestLoader = std::function<Status(const std::string &version, Manifest &manifest)>;
Status SelectCompatibleVersion(std::vector<std::string> versions, const std::string &latest, const std::string &installed,
                               const SelectionOptions &options, MachineArchitecture machine, const ManifestLoader &load,
                               std::string &version, Manifest &manifest);
std::string EffectiveInstallerType(const InstallerEntry &installer);
Status RunManifestSelfTests();

} // namespace lntget
