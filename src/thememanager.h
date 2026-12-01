#pragma once

#include <QHash>
#include <QObject>
#include <QPalette>
#include <QString>
#include <QStringList>

class QApplication;

// Widget-chrome themes built from src/themes/*.qss (Qt resources ":/themes/").
//
// base.qss is a stylesheet template whose colors are @tokens. Every other
// <name>.qss defines one theme: "@token: value;" lines provide the colors,
// "@palette-<Role>: value;" lines set QPalette roles, "@title: ...;" is the
// display name, and any remaining rules are appended after the base sheet as
// theme-specific overrides. Persistence is up to the caller.
class ThemeManager : public QObject
{
    Q_OBJECT

public:
    static QString defaultTheme();   // "dark"
    static QString resourceDir();    // ":/themes"

    explicit ThemeManager(QObject *parent = nullptr);

    QStringList availableThemes() const;          // sorted, default first
    bool hasTheme(const QString &name) const;
    QString displayName(const QString &name) const;
    QString currentTheme() const;                 // empty until apply() succeeds

    QString styleSheet(const QString &name) const;                        // resolved; empty if unknown
    QPalette palette(const QString &name, const QPalette &base = QPalette()) const;
    QStringList unresolvedTokens(const QString &name) const;              // tokens used in base but undefined

    // Sets the application palette and stylesheet. Returns false (and leaves
    // the current theme untouched) if the theme is unknown.
    bool apply(QApplication &app, const QString &name);

public slots:
    // Switches dark <-> light (any other theme goes back to dark) on the
    // application last passed to apply(), or qApp.
    bool toggle();

signals:
    void themeChanged(const QString &name);

private:
    struct Theme {
        QString title;
        QHash<QString, QString> tokens;
        QHash<QString, QString> paletteColors;
        QString overrides;
    };
    Theme load(const QString &name) const;

    QString m_baseTemplate;
    QString m_current;
    QApplication *m_app = nullptr;
    QPalette m_initialPalette;
    bool m_haveInitialPalette = false;
};
