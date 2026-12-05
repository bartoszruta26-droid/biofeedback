#pragma once
#include <string>

namespace tui {
// ncurses interprets tab, LF, CR and other control bytes as cursor operations.
// External record labels and device names must be rendered as one line.
inline std::string singleLineText(std::string value) {
    for (char& ch : value) {
        const auto byte = static_cast<unsigned char>(ch);
        if (byte < 0x20 || byte == 0x7f) ch = ' ';
    }
    return value;
}
}
