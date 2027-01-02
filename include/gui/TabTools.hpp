#pragma once

#include <QAbstractButton>
#include <QAction>
#include <QMenu>
#include <QPointer>
#include <QTabWidget>
#include <QToolButton>

namespace gui {

// Keep each card in charge of its commands, shortcuts and session locks.
// Standalone cards still expose their original controls without a menu bar.
inline void moveToTools(QMenu* menu, QTabWidget* tabs, QWidget* page,
                        const QString& id, const QString& label = {})
{
    auto* button = page->findChild<QAbstractButton*>(id);
    Q_ASSERT_X(button, "moveToTools", qPrintable(id));
    if (!button) return;
    auto* picker = qobject_cast<QToolButton*>(button);
    auto* choices = picker ? picker->menu() : nullptr;
    if (picker && (!choices || choices->actions().isEmpty())) return;

    const auto bind = [=](QAction* source) {
        auto* item = menu->addAction(source ? source->icon() : button->icon(),
            source ? source->text() : (label.isEmpty() ? button->text() : label));
        item->setStatusTip(button->toolTip());
        if (!source && button->isCheckable()) {
            item->setCheckable(true);
            item->setChecked(button->isChecked());
            QObject::connect(button, &QAbstractButton::toggled, item, &QAction::setChecked);
        }
        const QPointer<QAbstractButton> control(button);
        const QPointer<QAction> command(source);
        const bool fileChoice = source != nullptr;
        const auto available = [=]() {
            return control && tabs->currentWidget() == page && control->isEnabled()
                && (!fileChoice || (command && command->isEnabled() && command->isVisible()));
        };
        const auto refresh = [=]() {
            item->setVisible(control && tabs->currentWidget() == page);
            item->setEnabled(available());
            if (control && item->isCheckable()) item->setChecked(control->isChecked());
        };
        QObject::connect(tabs, &QTabWidget::currentChanged, item, refresh);
        QObject::connect(menu, &QMenu::aboutToShow, item, refresh);
        QObject::connect(item, &QAction::triggered, tabs, [=]() {
            // The session or selection may have changed while the menu was open.
            if (!available()) { refresh(); return; }
            if (fileChoice) command->trigger();
            else control->click();
        });
        refresh();
    };
    if (choices) {
        for (auto* choice : choices->actions()) bind(choice);
    } else {
        bind(nullptr);
    }
    button->hide();
}

} // namespace gui
