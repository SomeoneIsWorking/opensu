#include <cstddef>
#include <string>

#include "process_table.hpp"

namespace opensu::launch::table {

std::string programOf(ProcessId pid) {
    const std::string line = commandLine(pid);
    const std::string first = line.substr(0, line.find('\0'));
    const std::size_t slash = first.find_last_of("/\\");
    return slash == std::string::npos ? first : first.substr(slash + 1);
}

} // namespace opensu::launch::table
