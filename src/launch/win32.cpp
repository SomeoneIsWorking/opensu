#include "win32.hpp"

#include <algorithm>
#include <cwchar>
#include <cwctype>
#include <utility>

#include "child_environment.hpp"

namespace opensu::launch::win32 {
namespace {

/// The variable's name in a "NAME=value" entry, upper-cased: Windows compares names ignoring case.
std::wstring nameOf(const std::wstring& entry) {
    // A name may start with '=' ("=C:=C:\\"), so the separator is searched after the first char.
    const std::size_t equals = entry.find(L'=', 1);
    std::wstring name = entry.substr(0, equals);
    std::ranges::transform(name, name.begin(), [](wchar_t c) {
        return static_cast<wchar_t>(std::towupper(c));
    });
    return name;
}

/// `argument` quoted so CommandLineToArgvW reads it back unchanged.
void appendQuoted(std::wstring& line, const std::wstring& argument) {
    if (!argument.empty() && argument.find_first_of(L" \t\n\v\"") == std::wstring::npos) {
        line += argument;
        return;
    }
    line.push_back(L'"');
    for (auto it = argument.begin();; ++it) {
        std::size_t backslashes = 0;
        while (it != argument.end() && *it == L'\\') {
            ++it;
            ++backslashes;
        }
        if (it == argument.end()) {
            line.append(backslashes * 2, L'\\');
            break;
        }
        if (*it == L'"') {
            line.append(backslashes * 2 + 1, L'\\');
        } else {
            line.append(backslashes, L'\\');
        }
        line.push_back(*it);
    }
    line.push_back(L'"');
}

} // namespace

std::wstring commandLine(const std::string& program, const std::vector<std::string>& args) {
    std::wstring line;
    appendQuoted(line, wide(program));
    for (const std::string& arg : args) {
        line.push_back(L' ');
        appendQuoted(line, wide(arg));
    }
    return line;
}

std::wstring environmentBlock(const std::vector<std::string>& added) {
    std::vector<std::wstring> entries;
    if (wchar_t* own = GetEnvironmentStringsW(); own != nullptr) {
        for (const wchar_t* at = own; *at != L'\0'; at += std::wcslen(at) + 1) {
            if (std::wstring entry{at}; !forOpenSuAlone(narrow(nameOf(entry)))) {
                entries.push_back(std::move(entry));
            }
        }
        FreeEnvironmentStringsW(own);
    }
    for (const std::string& entry : added) {
        std::wstring set = wide(entry);
        const std::wstring name = nameOf(set);
        std::erase_if(entries, [&name](const std::wstring& kept) {
            return nameOf(kept) == name;
        });
        entries.push_back(std::move(set));
    }
    std::ranges::sort(entries, [](const std::wstring& a, const std::wstring& b) {
        return nameOf(a) < nameOf(b);
    });
    std::wstring block;
    for (const std::wstring& entry : entries) {
        block += entry;
        block.push_back(L'\0');
    }
    block.push_back(L'\0');
    return block;
}

} // namespace opensu::launch::win32
