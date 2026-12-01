#include "thememanager.h"

#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QGroupBox>
#include <QIcon>
#include <QImageReader>
#include <QLineEdit>
#include <QMainWindow>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStyle>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QtTest>

namespace {

QStringList g_messages;

void collectMessages(QtMsgType type, const QMessageLogContext &, const QString &msg)
{
    if (type != QtDebugMsg && type != QtInfoMsg)
        g_messages << msg;
}

// Applies `qss` to the application, polishes a representative widget tree and
// returns every warning Qt emitted while doing so.
QStringList applyStyleSheet(const QString &qss)
{
    g_messages.clear();
    const QtMessageHandler previous = qInstallMessageHandler(collectMessages);

    qApp->setStyleSheet(qss);
    QMainWindow window;
    auto *central = new QWidget(&window);
    auto *layout = new QVBoxLayout(central);
    auto *group = new QGroupBox(QStringLiteral("Group"), central);
    auto *tabs = new QTabWidget(central);
    tabs->addTab(new QPlainTextEdit(tabs), QStringLiteral("Log"));
    auto *table = new QTableWidget(3, 3, central);
    table->setItem(0, 0, new QTableWidgetItem(QStringLiteral("x")));
    layout->addWidget(group);
    layout->addWidget(tabs);
    layout->addWidget(table);
    layout->addWidget(new QPushButton(QStringLiteral("Start"), central));
    layout->addWidget(new QLineEdit(central));
    layout->addWidget(new QComboBox(central));
    window.setCentralWidget(central);
    for (QWidget *w : window.findChildren<QWidget *>())
        w->ensurePolished();
    QCoreApplication::processEvents();

    qInstallMessageHandler(previous);
    return g_messages;
}

} // namespace

class TestResources : public QObject
{
    Q_OBJECT

private slots:
    void styleSheetsAreBundled_data()
    {
        QTest::addColumn<QString>("path");
        for (const char *file : {"base", "dark", "light", "high-contrast"})
            QTest::newRow(file) << ThemeManager::resourceDir() + QLatin1Char('/') + QLatin1String(file)
                                       + QStringLiteral(".qss");
    }

    void styleSheetsAreBundled()
    {
        QFETCH(QString, path);
        QFile f(path);
        QVERIFY2(f.open(QIODevice::ReadOnly | QIODevice::Text), qPrintable(f.errorString()));
        QVERIFY(f.size() > 0);
    }

    void invalidStyleSheetIsReported()
    {
        // Negative control: proves the warning capture below can detect parse errors.
        const QStringList warnings = applyStyleSheet(QStringLiteral("QWidget { color: "));
        qApp->setStyleSheet(QString());
        QVERIFY2(!warnings.isEmpty(), "Qt did not warn about a broken stylesheet");
    }

    void themesApplyWithoutWarnings_data()
    {
        QTest::addColumn<QString>("theme");
        const QStringList themes = ThemeManager().availableThemes();
        QVERIFY(themes.contains(ThemeManager::defaultTheme()));
        for (const QString &theme : themes)
            QTest::newRow(qPrintable(theme)) << theme;
    }

    void themesApplyWithoutWarnings()
    {
        QFETCH(QString, theme);
        const QString qss = ThemeManager().styleSheet(theme);
        QVERIFY(qss.contains(QLatin1String("QMainWindow")));
        QVERIFY2(!qss.contains(QLatin1Char('@')), "unresolved theme token");

        const QStringList warnings = applyStyleSheet(qss);
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join(QLatin1Char('\n'))));
        QCOMPARE(qApp->styleSheet(), qss);

        QPushButton button;
        button.ensurePolished();
        QCOMPARE(QByteArray(button.style()->metaObject()->className()),
                 QByteArray("QStyleSheetStyle"));
        qApp->setStyleSheet(QString());
    }

    void imagesLoad_data()
    {
        QTest::addColumn<QString>("path");
        const QStringList files = QDir(QStringLiteral(":/img/img")).entryList(QDir::Files);
        QVERIFY(files.contains(QStringLiteral("flight-icon.jfif")));
        QVERIFY(files.contains(QStringLiteral("off-icon.jpg")));
        QVERIFY(files.contains(QStringLiteral("on-icon.jpg")));
        for (const QString &name : files)
            QTest::newRow(qPrintable(name)) << QStringLiteral(":/img/img/") + name;
    }

    void imagesLoad()
    {
        QFETCH(QString, path);

        QImageReader reader(path);
        QVERIFY2(reader.canRead(), qPrintable(reader.errorString()));
        QCOMPARE(reader.format(), QByteArray("jpeg"));
        const QImage image = reader.read();
        QVERIFY2(!image.isNull(), qPrintable(reader.errorString()));

        const QPixmap pixmap(path);
        QVERIFY(!pixmap.isNull());
        QCOMPARE(pixmap.size(), image.size());

        const QIcon icon(path);
        QVERIFY(!icon.isNull());
        QVERIFY(!icon.pixmap(QSize(32, 32)).isNull());
    }
};

QTEST_MAIN(TestResources)
#include "tst_resources.moc"
