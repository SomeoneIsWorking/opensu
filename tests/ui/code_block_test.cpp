// CodeBlock's lines: four groups each, the rest on the last.
#include "code_block.hpp"

#include <cstdio>
#include <string>
#include <vector>

#include "check.hpp"
#include "support/fake_interface_text.hpp"
#include "support/test_main.hpp"

namespace {

using namespace opensu;
using opensu::test::expect;

void fourGroupsALine() {
    test::FakeInterfaceText face;
    const ui::CodeBlock code{face, "AAAA BBBB CCCC DDDD EEEE FF"};
    expect(code.lines() == std::vector<std::string>{"AAAA BBBB CCCC DDDD", "EEEE FF"},
           "a line has four groups and the last has the rest");
    const ui::CodeBlock whole{face, "AAAA BBBB CCCC DDDD"};
    expect(whole.lines().size() == 1, "four groups are one line");
}

} // namespace

int main() try {
    fourGroupsALine();
    std::printf("code_block: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
