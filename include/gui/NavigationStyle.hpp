#pragma once

#include <QPalette>
#include <QString>
#include <QStyle>
#include <QIcon>
#include <QWidget>
#include <QAbstractButton>
#include <QToolButton>
#include <QVariant>

namespace gui::navigation {

// A separate shell theme: clinical panels and their calibrated plots retain
// their established presentation until they pass a full contrast review.
inline QString normalizedTheme(const QString& value)
{
    if (value == QStringLiteral("dark") || value == QStringLiteral("system"))
        return value;
    return QStringLiteral("light");
}

inline bool useDarkNavigation(const QString& preference, const QPalette& system)
{
    const QString mode = normalizedTheme(preference);
    return mode == QStringLiteral("dark") ||
        (mode == QStringLiteral("system") && system.color(QPalette::Window).lightness() < 128);
}

inline QString styleSheet(bool comfortable, bool dark)
{
    const int font = comfortable ? 11 : 9;
    const int vertical = comfortable ? 9 : 5;
    const int horizontal = comfortable ? 16 : 9;
    const QString base = QStringLiteral(
        "QMainWindow{background:#f3f6fb;color:#18263a;font-size:8pt;}"
        "QWidget{font-size:8pt;}"
        "QTabWidget::pane{border:1px solid #dce4ef;background:white;border-radius:8px;}"
        "QTabBar::tab{background:#e9eef5;color:#40516a;padding:3px 5px;font-size:8pt;}"
        "QTabBar::tab:selected{background:white;color:#087f82;font-weight:700;}"
        "QFrame#dashboardCard{background:white;border:1px solid #dce4ef;border-radius:10px;}"
        "QLabel#dashboardValue{color:#14243a;font-size:10pt;font-weight:700;}"
        "QPushButton{background:#087f82;color:white;border:1px solid transparent;"
        "border-radius:6px;padding:3px 5px;font-size:8pt;font-weight:600;}"
        "QPushButton:hover{background:#06696c;}"
        "QPushButton:pressed{background:#055558;}"
        "QPushButton:focus{border:2px solid #152e50;}"
        "QPushButton:disabled{background:#e3e8ef;color:#536176;}"
        "QToolButton{background:#e9eef5;color:#24364d;border:1px solid #cbd5e1;border-radius:6px;padding:4px;}"
        "QToolButton:hover{background:#dce7f1;}"
        "QToolButton:pressed{background:#cbd9e7;}"
        "QToolButton:focus{border:2px solid #152e50;}"
        "QToolButton:disabled{background:#e3e8ef;color:#536176;}");

    // Placeholders are replaced by named tokens so the color roles stay
    // synchronized across menu bars, popup menus and the primary tab bar.
    QString navigation = QStringLiteral(
        "QMenuBar{background:@surface@;color:@text@;border-bottom:1px solid @border@;font-size:%1pt;}"
        "QMenuBar::item{padding:%2px %3px;background:transparent;}"
        "QMenuBar::item:selected,QMenuBar::item:pressed{background:@hover@;color:@accent@;}"
        "QMenu{background:@surface@;color:@text@;border:1px solid @border@;padding:4px;font-size:%1pt;}"
        "QMenu::item{padding:%2px %3px;}"
        "QMenu::item:selected{background:@hover@;color:@accent@;}"
        "QMenu::item:disabled{color:@muted@;}"
        "QMenu::separator{height:1px;background:@border@;margin:3px 5px;}"
        "QTabBar#mainNavigationBar::tab{background:@inactive@;color:@text@;font-size:%1pt;padding:%2px %3px;border:0;border-bottom:2px solid transparent;}"
        "QTabBar#mainNavigationBar::tab:selected{background:@surface@;color:@accent@;border-bottom:2px solid @accent@;font-weight:700;}"
        "QTabBar#mainNavigationBar::tab:hover:!selected{background:@hover@;}"
        "QTabBar#mainNavigationBar::tab:disabled{color:@muted@;background:@inactive@;}"
        "QWidget#navigationDashboard{background:@canvas@;color:@text@;}"
        "QWidget#navigationDashboard QFrame#dashboardCard{background:@surface@;border:1px solid @border@;border-radius:10px;}"
        "QWidget#navigationDashboard QLabel{color:@text@;background:transparent;}"
        "QWidget#navigationDashboard QLabel#dashboardTitle{font-size:14pt;font-weight:700;}"
        "QWidget#navigationDashboard QLabel#dashboardValue{font-size:12pt;font-weight:700;}"
        "QWidget#navigationDashboard QLabel[dashboardRole=\"heading\"]{color:@muted@;font-weight:600;}"
        "QWidget#navigationDashboard QLabel[dashboardRole=\"detail\"]{color:@muted@;}"
        "QWidget#navigationDashboard QComboBox{background:@surface@;color:@text@;border:1px solid @border@;border-radius:6px;padding:4px;}"
        "QWidget#navigationDashboard QComboBox QAbstractItemView{background:@surface@;color:@text@;selection-background-color:@hover@;selection-color:@accent@;}"
        "QLabel[connectionState=\"connected\"],QWidget#navigationDashboard QLabel#dashboardValue[connectionState=\"connected\"]{color:@connectedText@;background:@connectedBg@;border-radius:6px;padding:4px 8px;font-weight:700;}"
        "QLabel[connectionState=\"disconnected\"],QWidget#navigationDashboard QLabel#dashboardValue[connectionState=\"disconnected\"]{color:@disconnectedText@;background:@disconnectedBg@;border-radius:6px;padding:4px 8px;font-weight:700;}"
        "QPushButton[buttonRole=\"secondary\"]{background:#e9eef5;color:#24364d;border:1px solid #cbd5e1;}"
        "QPushButton[buttonRole=\"secondary\"]:hover{background:#dce7f1;}"
        "QPushButton[buttonRole=\"secondary\"]:pressed{background:#cbd9e7;}"
        "QPushButton[buttonRole=\"secondary\"]:focus{border:2px solid #152e50;}"
        "QPushButton[buttonRole=\"secondary\"]:disabled{background:#e3e8ef;color:#536176;}"
        "QPushButton[buttonRole=\"stop\"]{background:#fce8e6;color:#90231d;border:1px solid #b42318;}"
        "QPushButton[buttonRole=\"stop\"]:hover{background:#f8d3cf;}"
        "QPushButton[buttonRole=\"stop\"]:pressed{background:#f3b8b2;}"
        "QPushButton[buttonRole=\"stop\"]:focus{border:2px solid #152e50;}"
        "QPushButton[buttonRole=\"stop\"]:disabled{background:#e3e8ef;color:#536176;border:1px solid #cbd5e1;}"
        "QPushButton[buttonRole=\"destructive\"]{background:#a8221c;color:white;border:1px solid #8a1b16;}"
        "QPushButton[buttonRole=\"destructive\"]:hover{background:#921e18;}"
        "QPushButton[buttonRole=\"destructive\"]:pressed{background:#771811;}"
        "QPushButton[buttonRole=\"destructive\"]:focus{border:2px solid white;}"
        "QPushButton[buttonRole=\"destructive\"]:disabled{background:#e3e8ef;color:#536176;border:1px solid #cbd5e1;}")
        .arg(font).arg(vertical).arg(horizontal);
    navigation.replace(QStringLiteral("@surface@"), dark ? QStringLiteral("#182435") : QStringLiteral("#ffffff"));
    navigation.replace(QStringLiteral("@canvas@"), dark ? QStringLiteral("#111b29") : QStringLiteral("#f3f6fb"));
    navigation.replace(QStringLiteral("@text@"), dark ? QStringLiteral("#e5edf7") : QStringLiteral("#18263a"));
    navigation.replace(QStringLiteral("@border@"), dark ? QStringLiteral("#415168") : QStringLiteral("#cbd5e1"));
    navigation.replace(QStringLiteral("@hover@"), dark ? QStringLiteral("#294b51") : QStringLiteral("#dcefeb"));
    navigation.replace(QStringLiteral("@accent@"), dark ? QStringLiteral("#9fe4df") : QStringLiteral("#075e61"));
    navigation.replace(QStringLiteral("@inactive@"), dark ? QStringLiteral("#253347") : QStringLiteral("#e9eef5"));
    navigation.replace(QStringLiteral("@muted@"), dark ? QStringLiteral("#b1bed0") : QStringLiteral("#64748b"));
    navigation.replace(QStringLiteral("@connectedText@"), dark ? QStringLiteral("#a7f3d0") : QStringLiteral("#14532d"));
    navigation.replace(QStringLiteral("@connectedBg@"), dark ? QStringLiteral("#143c31") : QStringLiteral("#dcfce7"));
    navigation.replace(QStringLiteral("@disconnectedText@"), dark ? QStringLiteral("#fde68a") : QStringLiteral("#78350f"));
    navigation.replace(QStringLiteral("@disconnectedBg@"), dark ? QStringLiteral("#422f18") : QStringLiteral("#fef3c7"));
    return base + navigation;
}

// Status colors supplement the explicit text; only the affected label is repolished.
inline void setConnectionState(QWidget& label, bool connected)
{
    const QString state = connected ? QStringLiteral("connected") : QStringLiteral("disconnected");
    if (label.property("connectionState").toString() == state) return;
    label.setProperty("connectionState", state);
    label.style()->unpolish(&label);
    label.style()->polish(&label);
    label.update();
}

// Standard Qt icons work without a downloaded icon theme or emoji fonts.
// A themed icon is optional; the native standard pixmap is the fallback.
inline QIcon icon(const QWidget& widget, const QString& themeName, QStyle::StandardPixmap fallback)
{
    const QIcon standard = widget.style()->standardIcon(fallback, nullptr, &widget);
    return QIcon::fromTheme(themeName, standard);
}

// Roles describe intent, not the current enabled state. Qt retains
// ownership of click delivery, shortcuts, focus and disabled behavior.
enum class ButtonRole { Primary, Secondary, Stop, Destructive };

inline QString roleName(ButtonRole role)
{
    switch (role) {
    case ButtonRole::Primary: return QStringLiteral("primary");
    case ButtonRole::Secondary: return QStringLiteral("secondary");
    case ButtonRole::Stop: return QStringLiteral("stop");
    case ButtonRole::Destructive: return QStringLiteral("destructive");
    }
    return QStringLiteral("secondary");
}

inline void setButtonRole(QAbstractButton& button, ButtonRole role)
{
    const QString name = roleName(role);
    if (button.property("buttonRole").toString() == name) return;
    button.setProperty("buttonRole", name);
    // Refresh only the changed control, not the entire workspace.
    button.style()->unpolish(&button);
    button.style()->polish(&button);
    button.update();
}

inline void configureButton(QAbstractButton& button, ButtonRole role,
                            const QString& themeName, QStyle::StandardPixmap fallback)
{
    setButtonRole(button, role);
    button.setIcon(icon(button, themeName, fallback));
    if (auto* tool = qobject_cast<QToolButton*>(&button))
        tool->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
}

} // namespace gui::navigation
