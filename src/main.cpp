#include "mainwindow.h"
#include "thememanager.h"
#include <QApplication>
#include <QStyleFactory>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    auto *themes = new ThemeManager(&app);
    themes->apply(app, ThemeManager::defaultTheme());

    MainWindow m_MainWindow;
    m_MainWindow.show();
    return app.exec();
}



