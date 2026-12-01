#include "thememanager.h"

#include <QApplication>
#include <QFile>
#include <QImage>
#include <QLineEdit>
#include <QMainWindow>
#include <QSignalSpy>
#include <QVBoxLayout>
#include <QtTest>

namespace {

double luminance(const QColor &c)
{
    auto channel = [](double v) {
        v /= 255.0;
        return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * channel(c.red()) + 0.7152 * channel(c.green()) + 0.0722 * channel(c.blue());
}

double contrast(const QColor &a, const QColor &b)
{
    const double la = luminance(a), lb = luminance(b);
    return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}

QApplication &app() { return *qobject_cast<QApplication *>(QCoreApplication::instance()); }

} // namespace

class TestThemes : public QObject
{
    Q_OBJECT

private slots:
    void resourcesAreCompiledIn()
    {
        for (const char *file : {"base", "dark", "light", "high-contrast"}) {
            QFile f(ThemeManager::resourceDir() + QLatin1Char('/') + QLatin1String(file) + QStringLiteral(".qss"));
            QVERIFY2(f.open(QIODevice::ReadOnly), file);
            QVERIFY(f.size() > 0);
        }
        QVERIFY(!QFile::exists(QStringLiteral(":/qss/style.qss")));
    }

    void listsThemesDefaultFirst()
    {
        ThemeManager tm;
        const QStringList themes = tm.availableThemes();
        QCOMPARE(themes.value(0), ThemeManager::defaultTheme());
        QVERIFY(themes.contains(QStringLiteral("light")));
        QVERIFY(themes.contains(QStringLiteral("high-contrast")));
        QVERIFY(!themes.contains(QStringLiteral("base")));
        QVERIFY(!tm.hasTheme(QStringLiteral("base")));
        QCOMPARE(tm.displayName(QStringLiteral("dark")), QStringLiteral("Dark"));
        QCOMPARE(tm.displayName(QStringLiteral("high-contrast")), QStringLiteral("High contrast"));
        QVERIFY(tm.currentTheme().isEmpty());
    }

    void everyThemeResolvesAllTokens_data()
    {
        QTest::addColumn<QString>("theme");
        for (const QString &t : ThemeManager().availableThemes())
            QTest::newRow(qPrintable(t)) << t;
    }
    void everyThemeResolvesAllTokens()
    {
        QFETCH(QString, theme);
        ThemeManager tm;
        QCOMPARE(tm.unresolvedTokens(theme), QStringList());
        const QString qss = tm.styleSheet(theme);
        QVERIFY(qss.size() > 5000);
        QVERIFY2(!qss.contains(QLatin1Char('@')), qPrintable(theme));
        QCOMPARE(qss.count(QLatin1Char('{')), qss.count(QLatin1Char('}')));
    }

    void everyThemeHasReadableText_data() { everyThemeResolvesAllTokens_data(); }
    void everyThemeHasReadableText()
    {
        QFETCH(QString, theme);
        const QPalette p = ThemeManager().palette(theme);
        QVERIFY(contrast(p.color(QPalette::WindowText), p.color(QPalette::Window)) >= 4.5);
        QVERIFY(contrast(p.color(QPalette::Text), p.color(QPalette::Base)) >= 4.5);
        QVERIFY(contrast(p.color(QPalette::ButtonText), p.color(QPalette::Button)) >= 4.5);
        if (theme != ThemeManager::defaultTheme()) // dark keeps the legacy white-on-#04b97f selection
            QVERIFY(contrast(p.color(QPalette::HighlightedText), p.color(QPalette::Highlight)) >= 3.0);
    }

    void darkReproducesLegacyLook()
    {
        ThemeManager tm;
        const QString qss = tm.styleSheet(QStringLiteral("dark"));
        QVERIFY(qss.contains(QStringLiteral("QMainWindow {\n        background-color:#1e1d23;\n}")));
        QVERIFY(qss.contains(QStringLiteral("color: #d3dae3;\n        padding: 2px;\n        background-color: #100E19;")));
        QVERIFY(qss.contains(QStringLiteral("stop:0 #C0DB50, stop:0.4 #C0DB50, stop:0.5 #100E19")));
        QVERIFY(qss.contains(QStringLiteral("QSlider::add-page:horizontal {\n    background: white;")));

        const QPalette p = tm.palette(QStringLiteral("dark"));
        QCOMPARE(p.color(QPalette::Window), QColor("#1e1d23"));
        QCOMPARE(p.color(QPalette::WindowText), QColor("#a9b7c6"));
        QCOMPARE(p.color(QPalette::Base), QColor("#1e1d23"));
        QCOMPARE(p.color(QPalette::Text), QColor("#a9b7c6"));
        QCOMPARE(p.color(QPalette::Button), QColor("#100E19"));
        QCOMPARE(p.color(QPalette::ButtonText), QColor("#d3dae3"));
        QCOMPARE(p.color(QPalette::AlternateBase), QColor("#C0DB50"));
        QCOMPARE(p.color(QPalette::Highlight), QColor("#04b97f"));
        QCOMPARE(p.color(QPalette::HighlightedText), QColor("white"));
        QCOMPARE(p.color(QPalette::ToolTipBase), QColor("#323232"));
        QCOMPARE(p.color(QPalette::ToolTipText), QColor("#a9b7c6"));
    }

    void applySetsPaletteStyleSheetAndSignal()
    {
        ThemeManager tm;
        QSignalSpy spy(&tm, &ThemeManager::themeChanged);
        QVERIFY(tm.apply(app(), QStringLiteral("light")));
        QCOMPARE(tm.currentTheme(), QStringLiteral("light"));
        QCOMPARE(app().styleSheet(), tm.styleSheet(QStringLiteral("light")));
        QCOMPARE(QApplication::palette().color(QPalette::Window), QColor("#f3f4f6"));
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0).toString(), QStringLiteral("light"));

        QVERIFY(tm.apply(app(), QStringLiteral("light")));
        QCOMPARE(spy.count(), 1);

        QVERIFY(!tm.apply(app(), QStringLiteral("no-such-theme")));
        QCOMPARE(tm.currentTheme(), QStringLiteral("light"));
        QCOMPARE(spy.count(), 1);
    }

    void toggleSwitchesDarkAndLight()
    {
        ThemeManager tm;
        QSignalSpy spy(&tm, &ThemeManager::themeChanged);
        QVERIFY(tm.apply(app(), QStringLiteral("dark")));
        QVERIFY(tm.toggle());
        QCOMPARE(tm.currentTheme(), QStringLiteral("light"));
        QVERIFY(tm.toggle());
        QCOMPARE(tm.currentTheme(), QStringLiteral("dark"));
        QCOMPARE(QApplication::palette().color(QPalette::Window), QColor("#1e1d23"));
        QVERIFY(tm.apply(app(), QStringLiteral("high-contrast")));
        QVERIFY(tm.toggle());
        QCOMPARE(tm.currentTheme(), QStringLiteral("dark"));
        QCOMPARE(spy.count(), 5);
    }

    void stylesheetPaintsWidgets_data()
    {
        QTest::addColumn<QString>("theme");
        QTest::addColumn<QColor>("window");
        QTest::addColumn<QColor>("base");
        QTest::newRow("dark") << "dark" << QColor("#1e1d23") << QColor("#1e1d23");
        QTest::newRow("light") << "light" << QColor("#f3f4f6") << QColor("#ffffff");
        QTest::newRow("high-contrast") << "high-contrast" << QColor("#000000") << QColor("#000000");
    }
    void stylesheetPaintsWidgets()
    {
        QFETCH(QString, theme);
        QFETCH(QColor, window);
        QFETCH(QColor, base);
        ThemeManager tm;
        QVERIFY(tm.apply(app(), theme));

        QMainWindow w;
        auto *central = new QWidget;
        auto *layout = new QVBoxLayout(central);
        layout->setContentsMargins(20, 20, 20, 20);
        auto *edit = new QLineEdit;
        edit->setMinimumHeight(30);
        layout->addWidget(edit);
        layout->addStretch();
        w.setCentralWidget(central);
        w.resize(200, 120);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));

        const QImage img = w.grab().toImage();
        QCOMPARE(QColor(img.pixel(5, 5)), window);
        const QImage field = edit->grab().toImage();
        QCOMPARE(QColor(field.pixel(field.width() / 2, field.height() / 2)), base);
    }
};

QTEST_MAIN(TestThemes)
#include "tst_themes.moc"
