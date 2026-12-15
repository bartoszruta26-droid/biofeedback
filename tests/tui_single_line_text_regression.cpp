// Offline presentation regression. No terminal or measurement source is needed.
#include "tui/SingleLineText.hpp"

#include <cstdlib>
#include <iostream>
#include <string>

static void expect(bool ok, const char* message)
{
    if (!ok) {
        std::cerr << message << '\n';
        std::exit(1);
    }
}

int main()
{
    using tui::singleLineText;
    const std::string polish = u8"Zażółć gęślą jaźń";
    const std::string sample = polish + "\tDrugi\r\nTrzeci" + '\x7f';
    const std::string expected = polish + " Drugi  Trzeci ";
    expect(singleLineText(sample) == expected, "replace only line-control bytes and DEL");
    expect(singleLineText(expected) == expected, "presentation is idempotent");
    expect(singleLineText("") == "", "empty label stays empty");
    expect(singleLineText("  Dwa  słowa  ") == "  Dwa  słowa  ", "keep normal spaces");
    const std::string whole = std::string("A\0B", 3) + u8"ą・Ł";
    expect(singleLineText(whole) == std::string("A B") + u8"ą・Ł",
           "keep the trailing UTF-8 label after a zero byte");
    expect(sample[polish.size()] == '\t', "leave caller's source untouched");
    return 0;
}
