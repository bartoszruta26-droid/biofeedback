#pragma once
#include <QJsonArray>
#include <QJsonObject>
#include <cmath>

namespace tab::measurementjson {

inline bool finiteNumber(const QJsonValue& value)
{
    return value.isDouble() && std::isfinite(value.toDouble());
}

// Only validate the structure consumed by the manual session view here.
// No clinical thresholds or interpretation of biomechanical metrics.
inline bool validSession(const QJsonObject& root)
{
    if (!root.value("sessionId").isString() ||
        root.value("sessionId").toString().trimmed().isEmpty() ||
        !root.value("patientId").isString() ||
        !root.value("series").isArray()) return false;
    const auto sampleField = root.value("samples");
    if (!sampleField.isUndefined() && !sampleField.isArray()) return false;
    const auto samples = sampleField.toArray();
    const auto series = root.value("series").toArray();
    if (samples.isEmpty() && series.isEmpty()) return false;
    if (series.size() > 3) return false;

    for (const auto& value : samples) {
        if (!value.isObject()) return false;
        const auto sample = value.toObject();
        const auto elapsed = sample.value("elapsedTimeSeconds");
        const auto unit = sample.value("unit");
        if (!finiteNumber(sample.value("value")) || !finiteNumber(elapsed) ||
            elapsed.toDouble() < 0 || !unit.isString() ||
            (unit.toString() != QStringLiteral("N") &&
             unit.toString() != QStringLiteral("count"))) return false;
    }

    bool seenSeries[3]{};
    for (const auto& value : series) {
        if (!value.isObject()) return false;
        const auto group = value.toObject();
        const auto number = group.value("seriesNumber");
        const int index = number.toInt(-1);
        if (!number.isDouble() || index < 1 || index > 3 || seenSeries[index - 1] ||
            !group.value("repetitions").isArray()) return false;
        seenSeries[index - 1] = true;
        const auto repetitions = group.value("repetitions").toArray();
        if (repetitions.size() > 8) return false;
        bool seenRep[8]{};
        for (const auto& item : repetitions) {
            if (!item.isObject()) return false;
            const auto rep = item.toObject();
            const auto number = rep.value("repNumber");
            const int index = number.toInt(-1);
            if (!number.isDouble() || index < 1 || index > 8 || seenRep[index - 1] ||
                !finiteNumber(rep.value("peakForce"))) return false;
            seenRep[index - 1] = true;
        }
    }
    return true;
}
} // namespace tab::measurementjson
