#pragma once

#include <QMessageBox>
#include <QString>
#include <QWidget>

namespace gui {

// Explicit operator approval, not merely a closed modal dialog. Keep
// deletion distinct from session stop and make cancellation the default.
inline bool confirmDestructiveAction(QWidget* parent, const QString& title,
                                      const QString& question, const QString& detail)
{
    QMessageBox dialog(QMessageBox::Warning, title, question,
        QMessageBox::Yes | QMessageBox::No, parent);
    dialog.setObjectName(QStringLiteral("destructiveConfirmation"));
    dialog.setTextFormat(Qt::PlainText);
    dialog.setInformativeText(detail);
    dialog.setDefaultButton(QMessageBox::No);
    dialog.setEscapeButton(QMessageBox::No);
    return dialog.exec() == QMessageBox::Yes;
}

} // namespace gui
