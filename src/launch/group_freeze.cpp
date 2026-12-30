#include "group_freeze.hpp"

#include <fstream>
#include <string>

#include "procfs.hpp"

namespace opensu::launch {

std::filesystem::path freezeFile(std::string_view cgroup, std::string_view scope,
                                 const std::filesystem::path& root) {
    // cgroup v2 has one line, "0::/user.slice/…/<scope>/…".
    constexpr std::string_view unified{"0::/"};
    const std::size_t line = cgroup.starts_with(unified) ? 0 : cgroup.find("\n0::/");
    if (scope.empty() || line == std::string_view::npos) {
        return {};
    }
    const std::string_view rest = cgroup.substr(cgroup.find(unified, line) + unified.size());
    const std::filesystem::path group{rest.substr(0, rest.find('\n'))};
    std::filesystem::path found{root};
    for (const std::filesystem::path& part : group) {
        found /= part;
        if (part == scope) {
            return found / "cgroup.freeze";
        }
    }
    return {};
}

std::filesystem::path groupFolder(ProcessId member, std::string_view scope) {
    return freezeFile(procfs::read(member, "cgroup"), scope, "/sys/fs/cgroup").parent_path();
}

bool freezeGroup(ProcessId member, std::string_view scope, bool frozen) {
    const std::filesystem::path file =
        freezeFile(procfs::read(member, "cgroup"), scope, "/sys/fs/cgroup");
    if (file.empty()) {
        return false;
    }
    std::ofstream out{file};
    out << (frozen ? '1' : '0') << std::flush;
    return out.good();
}

} // namespace opensu::launch
