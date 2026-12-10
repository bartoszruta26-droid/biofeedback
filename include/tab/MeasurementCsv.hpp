#pragma once
#include <QString>
#include <QStringList>
#include <QVector>
#include <array>
#include <cmath>
#include <utility>

namespace tab::measurementcsv {

// Statistics-only format for the existing three-series/eight-repetition
// measurement protocol. The bound is intentionally much larger than its
// largest normal 24-row export, but prevents unbounded reads.
constexpr int MaximumBytes = 256 * 1024;
struct Row {
    int series{0};
    int repetition{0};
    std::array<double, 13> metrics{};
};

inline QString header(bool withTimeBounds)
{
    QStringList fields = QStringLiteral(
        "Pacjent,Seria,Powtorzenie,Szczyt_N,CzasDoSzczytu_s,RiseRate_N_s,FallRate_N_s,"
        "Duration_s,StartTime_s,EndTime_s,TimeInTop8_s,TimeInBottom8_s,Impuls_Ns,"
        "AvgForce_N,MedianForce_N,ModeForce_N").split(',');
    if (!withTimeBounds) {
        fields.removeAt(8);
        fields.removeAt(8);
    }
    return fields.join(',');
}

inline bool parse(QString text, const QString& patient, QVector<Row>& result)
{
    if (text.isEmpty() || text.size() > MaximumBytes) return false;
    if (text.startsWith(QChar(0xfeff))) text.remove(0, 1);
    const auto lines = text.split('\n');
    const auto lineText = [](QString line) {
        if (line.endsWith('\r')) line.chop(1);
        return line;
    };
    const QString first = lineText(lines.first());
    const bool withTimeBounds = first == header(true);
    if (!withTimeBounds && first != header(false)) return false;
    const int columns = withTimeBounds ? 16 : 14;
    std::array<std::array<bool, 8>, 3> seen{};
    QVector<Row> staged;
    for (int i = 1; i < lines.size(); ++i) {
        const QString line = lineText(lines.at(i));
        if (line.trimmed().isEmpty()) continue;
        const auto parts = line.split(',');
        if (parts.size() != columns || parts[0] != patient || staged.size() >= 24) return false;
        Row row;
        bool seriesOk = false, repetitionOk = false;
        row.series = parts[1].toInt(&seriesOk);
        row.repetition = parts[2].toInt(&repetitionOk);
        if (!seriesOk || !repetitionOk || row.series < 1 || row.series > 3 ||
            row.repetition < 1 || row.repetition > 8) return false;
        auto& occupied = seen[row.series - 1][row.repetition - 1];
        if (occupied) return false;
        occupied = true;
        for (int col = 3; col < columns; ++col) {
            bool ok = false;
            const double value = parts[col].toDouble(&ok);
            if (!ok || !std::isfinite(value)) return false;
            const int metric = col - 3 + (!withTimeBounds && col >= 8 ? 2 : 0);
            row.metrics[metric] = value;
        }
        staged.append(row);
    }
    if (staged.isEmpty()) return false;
    result = std::move(staged);
    return true;
}

} // namespace tab::measurementcsv
