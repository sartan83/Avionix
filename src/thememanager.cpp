#include "thememanager.h"

#include <QStyle>
#include <QWidget>

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QMetaEnum>
#include <QRegularExpression>
#include <QSet>

namespace {

const QString kBaseName = QStringLiteral("base");
const QString kPalettePrefix = QStringLiteral("palette-");

QString readResource(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return QString::fromUtf8(f.readAll());
}

QString themePath(const QString &name)
{
    return ThemeManager::resourceDir() + QLatin1Char('/') + name + QStringLiteral(".qss");
}

const QRegularExpression &tokenDefinition()
{
    static const QRegularExpression re(
        QStringLiteral(R"(^[ \t]*@([A-Za-z][\w-]*)[ \t]*:[ \t]*([^;\n]*?)[ \t]*;[ \t]*$\n?)"),
        QRegularExpression::MultilineOption);
    return re;
}

const QRegularExpression &tokenReference()
{
    static const QRegularExpression re(QStringLiteral(R"(@([A-Za-z][\w-]*))"));
    return re;
}

} // namespace

QString ThemeManager::defaultTheme() { return QStringLiteral("dark"); }
QString ThemeManager::resourceDir() { return QStringLiteral(":/themes"); }

ThemeManager::ThemeManager(QObject *parent)
    : QObject(parent)
    , m_baseTemplate(readResource(themePath(kBaseName)))
{
}

QStringList ThemeManager::availableThemes() const
{
    QStringList names;
    const QStringList files = QDir(resourceDir()).entryList({QStringLiteral("*.qss")}, QDir::Files, QDir::Name);
    for (const QString &file : files) {
        const QString name = file.chopped(4);
        if (name != kBaseName)
            names << name;
    }
    if (names.removeOne(defaultTheme()))
        names.prepend(defaultTheme());
    return names;
}

bool ThemeManager::hasTheme(const QString &name) const
{
    return !name.isEmpty() && name != kBaseName && QFile::exists(themePath(name));
}

QString ThemeManager::displayName(const QString &name) const
{
    if (!hasTheme(name))
        return {};
    const Theme t = load(name);
    return t.title.isEmpty() ? name : t.title;
}

QString ThemeManager::currentTheme() const { return m_current; }

ThemeManager::Theme ThemeManager::load(const QString &name) const
{
    Theme t;
    QString text = readResource(themePath(name));
    QRegularExpressionMatchIterator it = tokenDefinition().globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        const QString key = m.captured(1);
        const QString value = m.captured(2);
        if (key == QLatin1String("title"))
            t.title = value;
        else if (key.startsWith(kPalettePrefix))
            t.paletteColors.insert(key.mid(kPalettePrefix.size()), value);
        else
            t.tokens.insert(key, value);
    }
    text.remove(tokenDefinition());
    t.overrides = text.trimmed();
    return t;
}

QString ThemeManager::styleSheet(const QString &name) const
{
    if (!hasTheme(name))
        return {};
    const Theme t = load(name);
    QString out;
    out.reserve(m_baseTemplate.size() + t.overrides.size() + 1);
    int last = 0;
    QRegularExpressionMatchIterator it = tokenReference().globalMatch(m_baseTemplate);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        out += m_baseTemplate.mid(last, m.capturedStart() - last);
        const auto value = t.tokens.constFind(m.captured(1));
        out += value != t.tokens.constEnd() ? *value : m.captured(0);
        last = m.capturedEnd();
    }
    out += m_baseTemplate.mid(last);
    if (!t.overrides.isEmpty())
        out += QLatin1Char('\n') + t.overrides + QLatin1Char('\n');
    return out;
}

QStringList ThemeManager::unresolvedTokens(const QString &name) const
{
    const Theme t = load(name);
    QSet<QString> missing;
    QRegularExpressionMatchIterator it = tokenReference().globalMatch(m_baseTemplate);
    while (it.hasNext()) {
        const QString key = it.next().captured(1);
        if (!t.tokens.contains(key))
            missing.insert(key);
    }
    QStringList list(missing.begin(), missing.end());
    list.sort();
    return list;
}

QPalette ThemeManager::palette(const QString &name, const QPalette &base) const
{
    QPalette p = base;
    if (!hasTheme(name))
        return p;
    const QMetaEnum roles = QMetaEnum::fromType<QPalette::ColorRole>();
    const Theme t = load(name);
    for (auto it = t.paletteColors.constBegin(); it != t.paletteColors.constEnd(); ++it) {
        bool ok = false;
        const int role = roles.keyToValue(it.key().toLatin1().constData(), &ok);
        const QColor color(it.value());
        if (!ok || !color.isValid()) {
            qWarning("ThemeManager: theme '%s' has invalid palette entry %s: %s", qPrintable(name),
                     qPrintable(it.key()), qPrintable(it.value()));
            continue;
        }
        p.setColor(QPalette::ColorRole(role), color);
    }
    return p;
}

bool ThemeManager::apply(QApplication &app, const QString &name)
{
    if (!hasTheme(name)) {
        qWarning("ThemeManager: unknown theme '%s'", qPrintable(name));
        return false;
    }
    if (!m_haveInitialPalette) {
        // Each theme starts from the palette the app had before any theme was applied.
        m_initialPalette = QPalette();
        m_haveInitialPalette = true;
    }
    m_app = &app;
    // Palette first so the stylesheet resolves against the new colors, then re-polish every live
    // widget: widgets already polished under the previous stylesheet keep stale colors otherwise.
    app.setPalette(palette(name, m_initialPalette));
    app.setStyleSheet(styleSheet(name));
    const QWidgetList widgets = QApplication::allWidgets();
    for (QWidget *w : widgets) {
        w->style()->unpolish(w);
        w->style()->polish(w);
        w->update();
    }
    const bool changed = name != m_current;
    m_current = name;
    if (changed)
        emit themeChanged(name);
    return true;
}

bool ThemeManager::toggle()
{
    QApplication *app = m_app ? m_app : qobject_cast<QApplication *>(QCoreApplication::instance());
    if (!app)
        return false;
    const QString light = QStringLiteral("light");
    return apply(*app, m_current == defaultTheme() ? light : defaultTheme());
}
