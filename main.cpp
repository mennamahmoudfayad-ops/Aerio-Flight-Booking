#include <QApplication>
#include <QFont>
#include <QGuiApplication>
#include <QScreen>
#include "mainwindow.h"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("Aerio");

    QFont font = app.font();                                           // first installed family is used
    font.setFamilies({"Inter", "Segoe UI", "Roboto", "Helvetica Neue", "Arial"});
    app.setFont(font);

    MainWindow w;

#if defined(Q_OS_ANDROID) || defined(Q_OS_IOS)
    w.showFullScreen();                                                // on the phone: full screen
#else
    // On the desktop: a phone-shaped window that fits the screen. The app column is at most 460 px wide
    // and stays centered, so even a maximized window never looks like a website.
    QRect avail = QGuiApplication::primaryScreen()->availableGeometry();
    int h = qMin(900, avail.height() - 80);
    int wd = qMin(460, avail.width() - 40);
    w.setMinimumSize(360, 600);
    w.resize(wd, h);
    w.move(avail.center() - QPoint(wd / 2, h / 2));
    w.show();
#endif

    return app.exec();
}
