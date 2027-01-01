#!/usr/bin/env bash
# Isolated C++ probe of DebugTab::setMaxLines; uses no Qt or actual logs.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd -P)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cat > "$tmp/probe.cpp" <<'CPP'
#include <algorithm>
#include <cassert>
#include <deque>
#include <limits>
#include <mutex>

static int qBound(int min, int value, int max) {
    return std::clamp(value, min, max);
}
struct Queue {
    std::deque<int> rows;
    int size() const { return static_cast<int>(rows.size()); }
    int head() const { return rows.front(); }
    void dequeue() { rows.pop_front(); }
};
struct DebugTab {
    Queue m_logEntries;
    int m_maxLines = 100;
    int rebuilt = 0;
    int updated = 0;
    std::mutex m_messageMutex;
    bool matchesFilter(int entry) const { return entry % 2 == 0; }
    void rebuildFilteredView() { ++rebuilt; }
    void updateLogControls() { ++updated; }
    void setMaxLines(int maxLines);
};
CPP
awk '
    /^void DebugTab::setMaxLines\(int maxLines\)$/ { emit = 1; found++ }
    emit { print }
    emit && /^}$/ { emit = 0; ended++ }
    END { if (found != 1 || ended != 1) exit 1 }
' "$root/src/tab/DebugTab.cpp" >> "$tmp/probe.cpp"
cat >> "$tmp/probe.cpp" <<'CPP'
int main() {
    for (const auto limit : {0, std::numeric_limits<int>::min()}) {
        DebugTab tab;
        tab.m_logEntries.rows = {2, 3, 4};
        tab.setMaxLines(limit);
        assert(tab.m_maxLines == 1);
        assert(tab.m_logEntries.size() == 1 && tab.m_logEntries.head() == 4);
        assert(tab.rebuilt == 1 && tab.updated == 0);
    }
    DebugTab upper;
    for (int i = 0; i < 10005; ++i) upper.m_logEntries.rows.push_back(i);
    upper.setMaxLines(std::numeric_limits<int>::max());
    assert(upper.m_maxLines == 10000);
    assert(upper.m_logEntries.size() == 10000 && upper.m_logEntries.head() == 5);
    assert(upper.m_logEntries.rows.back() == 10004);
    DebugTab empty;
    empty.setMaxLines(0);
    assert(empty.m_maxLines == 1 && empty.m_logEntries.size() == 0);
    assert(empty.rebuilt == 0 && empty.updated == 0);
}
CPP
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror "$tmp/probe.cpp" -o "$tmp/probe"
"$tmp/probe"
