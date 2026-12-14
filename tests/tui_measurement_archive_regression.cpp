#include "tui/MeasurementArchiveBuffer.hpp"
#include <QJsonObject>
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>

int main() {
    QJsonArray pending{QJsonObject{{"sequence", 1}}, QJsonObject{{"sequence", 2}}};
    const QJsonArray submitted = pending;
    pending.append(QJsonObject{{"sequence", 3}});
    // A failed request makes no acknowledgement: both original samples
    // and samples received while the request was in flight remain pending.
    assert(pending.size() == 3 && submitted.size() == 2);
    assert(!tui::acknowledgeMeasurementPrefix(pending, 4));
    assert(!tui::acknowledgeMeasurementPrefix(pending, -1));
    assert(pending.size() == 3 && pending.at(0) == submitted.at(0) && pending.at(1) == submitted.at(1));
    assert(!tui::acknowledgeMeasurementPrefix(pending, 0));
    assert(pending.size() == 3);
    assert(tui::acknowledgeMeasurementPrefix(pending, submitted.size()));
    assert(pending.size() == 1);
    assert(pending.first().toObject().value("sequence").toInt() == 3);
    assert(tui::acknowledgeMeasurementPrefix(pending, 1));
    assert(pending.isEmpty());
    // A fresh sample may have exactly the same payload as a submitted
    // one. The acknowledgement is positional, not a match on payload.
    const QJsonObject identical{{"sequence", 7}};
    const QJsonObject later{{"sequence", 8}};
    QJsonArray duplicates{identical};
    const int transmittedCount = duplicates.size();
    duplicates.append(identical);
    duplicates.append(later);
    assert(tui::acknowledgeMeasurementPrefix(duplicates, transmittedCount));
    assert(duplicates.size() == 2);
    assert(duplicates.at(0).toObject() == identical);
    assert(duplicates.at(1).toObject() == later);
    assert(tui::acknowledgeMeasurementPrefix(duplicates, 1));
    assert(duplicates.size() == 1 && duplicates.at(0).toObject() == later);
    return 0;
}
