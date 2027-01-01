#include "tab/MeasurementCsv.hpp"
#include <QString>
#include <QVector>
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>

int main()
{
    using namespace tab::measurementcsv;
    const QString patient = QStringLiteral("synthetic-chart");
    const QString prefix = header(true) + '\n';
    const QString row = patient + QStringLiteral(",1,1,1,2,3,4,5,6,7,8,9,10,11,12,13\n");
    QVector<Row> parsed;
    assert(parse(prefix + row, patient, parsed));
    assert(parsed.size() == 1 && parsed.first().series == 1 && parsed.first().repetition == 1);
    for (int i = 0; i < 13; ++i) assert(parsed.first().metrics[i] == i + 1);
    QString windowsCsv = prefix + row;
    windowsCsv.replace("\n", "\r\n");
    windowsCsv.prepend(QChar(0xfeff));
    assert(parse(windowsCsv, patient, parsed));
    assert(parsed.size() == 1 && parsed.first().metrics[12] == 13);
    // Exported or edited files need not end in a newline. In either
    // supported format the final complete data row is still a record.
    QString lastWithoutNewline = row;
    lastWithoutNewline.chop(1);
    assert(parse(prefix + lastWithoutNewline, patient, parsed));
    assert(parsed.size() == 1 && parsed.first().metrics[12] == 13);
    const QString legacyWithoutNewline = header(false) + '\n' + patient +
        QStringLiteral(",1,1,1,2,3,4,5,8,9,10,11,12,13");
    assert(parse(legacyWithoutNewline, patient, parsed));
    assert(parsed.size() == 1 && parsed.first().metrics[5] == 0 &&
           parsed.first().metrics[6] == 0 && parsed.first().metrics[12] == 13);
    assert(parse(prefix + row, patient, parsed));
    const auto before = parsed.first().metrics;
    assert(!parse(QString(MaximumBytes + 1, QChar('x')), patient, parsed));
    assert(parsed.size() == 1 && parsed.first().metrics == before);
    const auto rejects = [&](const QString& input, const QString& key = QStringLiteral("synthetic-chart")) {
        assert(!parse(input, key, parsed));
        assert(parsed.size() == 1 && parsed.first().metrics == before);
    };
    rejects(prefix + row, QStringLiteral("other-chart"));
    rejects(prefix + row + row);
    rejects(prefix);
    rejects(QStringLiteral("other header\n") + row);
    rejects(prefix + row + patient + QStringLiteral(",2,1,invalid,2,3,4,5,6,7,8,9,10,11,12,13\n"));
    rejects(prefix + patient + QStringLiteral(",4,1,1,2,3,4,5,6,7,8,9,10,11,12,13\n"));
    rejects(prefix + patient + QStringLiteral(",1,9,1,2,3,4,5,6,7,8,9,10,11,12,13\n"));
    // A missing or non-finite statistic is not zero. Reject the whole
    // replacement even when a valid first row has already been staged.
    const QString secondPrefix = patient + QStringLiteral(",2,1,");
    const QString secondSuffix = QStringLiteral(",2,3,4,5,6,7,8,9,10,11,12,13\n");
    for (const QString& invalid : {QString{}, QStringLiteral("NaN"),
                                  QStringLiteral("inf"), QStringLiteral("-inf"),
                                  QStringLiteral("1e999")}) {
        rejects(prefix + row + secondPrefix + invalid + secondSuffix);
    }
    assert(parse(prefix + row + secondPrefix + QStringLiteral("0") + secondSuffix,
                 patient, parsed));
    assert(parsed.size() == 2 && parsed.at(1).series == 2);
    assert(parsed.at(1).metrics[0] == 0.0 && parsed.at(1).metrics[1] == 2.0);
    const QString old = header(false) + '\n' + patient +
        QStringLiteral(",1,1,1,2,3,4,5,8,9,10,11,12,13\n");
    assert(parse(old, patient, parsed));
    assert(parsed.first().metrics[4] == 5 && parsed.first().metrics[5] == 0 &&
           parsed.first().metrics[6] == 0 && parsed.first().metrics[7] == 8);
    // The header determines the width of every row. Do not retain a
    // valid prefix from a mixed-width file or replace the previous result.
    const auto legacyRows = parsed;
    const QString rowWithoutTimes = patient +
        QStringLiteral(",2,1,1,2,3,4,5,8,9,10,11,12,13\n");
    assert(!parse(prefix + row + rowWithoutTimes, patient, parsed));
    assert(parsed.size() == legacyRows.size() &&
           parsed.first().metrics == legacyRows.first().metrics);
    assert(!parse(old + patient +
        QStringLiteral(",2,1,1,2,3,4,5,6,7,8,9,10,11,12,13\n"), patient, parsed));
    assert(parsed.size() == legacyRows.size() &&
           parsed.first().metrics == legacyRows.first().metrics);
    QString complete = prefix;
    for (int s = 1; s <= 3; ++s)
        for (int r = 1; r <= 8; ++r)
            complete += patient + QStringLiteral(",%1,%2,1,2,3,4,5,6,7,8,9,10,11,12,13\n").arg(s).arg(r);
    assert(parse(complete, patient, parsed) && parsed.size() == 24);

    // Stage a smaller replacement. A duplicated final row must not commit
    // the valid prefix or remove any of the 24 previously loaded rows.
    const auto retained = parsed;
    const QString replacementFirst = patient +
        QStringLiteral(",3,8,21,2,3,4,5,6,7,8,9,10,11,12,13\n");
    const QString replacementSecond = patient +
        QStringLiteral(",1,2,31,2,3,4,5,6,7,8,9,10,11,12,13\n");
    const QString replacement = prefix + replacementFirst + replacementSecond;
    assert(!parse(replacement + replacementSecond, patient, parsed));
    assert(parsed.size() == retained.size());
    for (int i = 0; i < retained.size(); ++i) {
        assert(parsed[i].series == retained[i].series);
        assert(parsed[i].repetition == retained[i].repetition);
        assert(parsed[i].metrics == retained[i].metrics);
    }
    // A final row without a newline still has to be complete and unique.
    // None of these malformed replacements may alter the retained archive.
    const auto assertRetained = [&] {
        assert(parsed.size() == retained.size());
        for (int i = 0; i < retained.size(); ++i) {
            assert(parsed[i].series == retained[i].series);
            assert(parsed[i].repetition == retained[i].repetition);
            assert(parsed[i].metrics == retained[i].metrics);
        }
    };
    // The patient key is checked on every row, not just the first.
    // A valid prefix must not replace the retained data if a later row
    // belongs to another entirely synthetic chart.
    const QString foreignTail = QStringLiteral(
        "different-synthetic-chart,1,2,31,2,3,4,5,6,7,8,9,10,11,12,13\n");
    assert(!parse(prefix + replacementFirst + foreignTail, patient, parsed));
    assertRetained();

    QString duplicateWithoutNewline = replacementSecond;
    duplicateWithoutNewline.chop(1);
    QString truncatedWithoutNewline = replacementSecond;
    truncatedWithoutNewline.chop(3); // remove the last statistic and newline
    assert(!parse(replacement + duplicateWithoutNewline, patient, parsed));
    assertRetained();
    assert(!parse(prefix + replacementFirst + truncatedWithoutNewline, patient, parsed));
    assertRetained();
    QString windowsWithoutNewline = prefix + replacementFirst + replacementSecond;
    windowsWithoutNewline.chop(1);
    windowsWithoutNewline.replace("\n", "\r\n");
    windowsWithoutNewline.prepend(QChar(0xfeff));
    assert(parse(windowsWithoutNewline, patient, parsed));
    assert(parsed.size() == 2 && parsed[0].metrics[0] == 21 && parsed[1].metrics[0] == 31);
    assert(parse(replacement, patient, parsed));
    assert(parsed.size() == 2);
    assert(parsed[0].series == 3 && parsed[0].repetition == 8 &&
           parsed[0].metrics[0] == 21 && parsed[0].metrics[12] == 13);
    assert(parsed[1].series == 1 && parsed[1].repetition == 2 &&
           parsed[1].metrics[0] == 31 && parsed[1].metrics[12] == 13);
}
