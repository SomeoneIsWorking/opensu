// group_freeze — holds every process of a systemd scope still and lets them go again, through the
// scope's cgroup. Only Linux has one; elsewhere nothing is held.
#pragma once

#include <filesystem>
#include <string_view>

#include "process_id.hpp"

namespace opensu::launch {

/// The `cgroup.freeze` file, under `root`, of `scope` in a process's `/proc/<pid>/cgroup` text;
/// empty when the process is not in that scope.
[[nodiscard]] std::filesystem::path freezeFile(std::string_view cgroup, std::string_view scope,
                                               const std::filesystem::path& root);

/// The cgroup folder of `scope`, found through its process `member`; empty when there is none.
[[nodiscard]] std::filesystem::path groupFolder(ProcessId member, std::string_view scope);

/// Holds `scope`, found through its process `member`, still or lets it go; whether it took.
bool freezeGroup(ProcessId member, std::string_view scope, bool frozen);

} // namespace opensu::launch
