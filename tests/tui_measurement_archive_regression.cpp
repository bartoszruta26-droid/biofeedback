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
    return 0;
}
