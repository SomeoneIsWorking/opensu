#include "handheld.hpp"

#include <fstream>
#include <string>

namespace paintedwall::device {

bool rogAlly(const std::filesystem::path& dmi) {
    std::ifstream file{dmi / "product_name"};
    std::string name;
    std::getline(file, name);
    return name.starts_with("ROG Ally");
}

} // namespace paintedwall::device
