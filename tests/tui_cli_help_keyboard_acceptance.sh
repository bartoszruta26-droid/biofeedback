#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# Isolated C++ test of the real option handling; no curses, login or device scan.
set -euo pipefail

root=${1:-$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)}
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT

cat >"$scratch/probe.cpp" <<'CPP'
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>
#define BIOFEEDBACK_BUILD_VERSION "fixture"
static std::vector<std::string> scanSerialPortCandidates() {
    std::abort();
}
int main(int argc, char** argv) {
CPP
awk '
    /^    if \(argc > 1\) \{$/ { start++; emit=1 }
    /^    auto apiClient = authenticateTuiUser\(\);$/ { stop++; emit=0 }
    emit { print }
    END { if (start != 1 || stop != 1) exit 1 }
' "$root/src/tui/main.cpp" >> "$scratch/probe.cpp"
cat >>"$scratch/probe.cpp" <<'CPP'
    // Falling through would enter the interactive path in the real program.
    return 99;
}
CPP

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror "$scratch/probe.cpp" -o "$scratch/probe"
run() {
    "$scratch/probe" "$1" </dev/null >"$scratch/stdout" 2>"$scratch/stderr"
    test ! -s "$scratch/stderr"
}
run --help
grep -Fx 'Without options: open the interactive terminal interface.' "$scratch/stdout"
grep -Fx 'Up/Down or Home/End select a module; Enter opens it.' "$scratch/stdout"

run --version
printf 'Biofeedback TUI fixture\n' | cmp - "$scratch/stdout"

run --status
grep -Fx 'TUI: ready' "$scratch/stdout"
if grep -Fq 'Enter opens it.' "$scratch/stdout"; then exit 1; fi
