#include "mainwindow.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QTimer>

#include <memory>

#include "core/appsettings.h"
#include "thememanager.h"

int main(int argc, char *argv[])
{
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
#endif
    QApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);

    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("Avionix"));
    QApplication::setApplicationName(QStringLiteral("Avionix"));
    QApplication::setApplicationVersion(QStringLiteral(AVIONIX_VERSION));

    QCommandLineParser cli;
    cli.setApplicationDescription(QStringLiteral("Avionix engine telemetry monitor"));
    cli.addHelpOption();
    cli.addVersionOption();
    const QCommandLineOption replayOpt(QStringLiteral("replay"),
        QStringLiteral("Replay an .avcap capture instead of the serial port."), QStringLiteral("file"));
    const QCommandLineOption speedOpt(QStringLiteral("speed"),
        QStringLiteral("Replay speed factor (default 1)."), QStringLiteral("factor"), QStringLiteral("1"));
    const QCommandLineOption loopOpt(QStringLiteral("loop"), QStringLiteral("Loop the replay."));
    const QCommandLineOption settingsOpt(QStringLiteral("settings"),
        QStringLiteral("Use an INI file for settings instead of the platform store."), QStringLiteral("ini"));
    const QCommandLineOption themeOpt(QStringLiteral("theme"),
        QStringLiteral("Theme to start with (overrides the saved one)."), QStringLiteral("name"));
    cli.addOptions({replayOpt, speedOpt, loopOpt, settingsOpt, themeOpt});
    cli.process(app);

    auto settings = cli.isSet(settingsOpt) ? std::make_unique<AppSettings>(cli.value(settingsOpt))
                                           : std::make_unique<AppSettings>();
    ThemeManager themes;
    const QString requested = cli.isSet(themeOpt) ? cli.value(themeOpt) : settings->theme();
    if (!themes.apply(app, requested))
        themes.apply(app, ThemeManager::defaultTheme());

    MainWindow window(settings.get(), &themes);
    window.show();

    if (cli.isSet(replayOpt)) {
        const QString path = cli.value(replayOpt);
        const double speed = cli.value(speedOpt).toDouble();
        const bool loop = cli.isSet(loopOpt);
        QTimer::singleShot(0, &window, [&window, path, speed, loop] {
            window.startReplay(path, speed > 0 ? speed : 1.0, loop);
        });
    }
    return app.exec();
}
