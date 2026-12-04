#pragma once

#include <QJsonArray>
#include <utility>

namespace tui {

// An acknowledgement removes only the submitted prefix. Samples appended
// during the request retain their order and are never replaced by a snapshot.
// The caller serializes mutations and calls this only after a confirmed save.
inline bool acknowledgeMeasurementPrefix(QJsonArray& pending, int acknowledgedCount) {
    if (acknowledgedCount <= 0 || acknowledgedCount > pending.size()) return false;
    QJsonArray remaining;
    for (int i = acknowledgedCount; i < pending.size(); ++i)
        remaining.append(pending.at(i));
    pending = std::move(remaining);
    return true;
}

} // namespace tui
