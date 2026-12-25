#include "window.h"
#include <QApplication>
#include <QStyleHints>
#include <QTextStream>
#include <cstring>

// kalky -e "2+2": the same engine for scripts. Always "." for decimals.
static int calculate(int argc, char **argv)
{
    QString e;
    for (int i = 2; i < argc; ++i) e += QString::fromLocal8Bit(argv[i]) + u' ';
    const calc::Value v = calc::evaluate(e, u'.', calc::Angle::Rad);
    QTextStream(v.ok() ? stdout : stderr) << (v.ok() ? calc::plain(v, {}) : errorText(v.err, v.what)) << '\n';
    return v.ok() ? 0 : 1;
}

int main(int argc, char **argv)
{
    if (argc > 1 && (!strcmp(argv[1], "-e") || !strcmp(argv[1], "--eval"))) return calculate(argc, argv);
    if (argc > 1 && !strcmp(argv[1], "--version")) { puts("Kalky " KALKY_VERSION); return 0; }
    if (argc > 1 && !strcmp(argv[1], "--help")) { puts("kalky              open the calculator\nkalky -e \"2+2\"     calculate and print (angles in radians)\nkalky --version"); return 0; }
    QApplication::setStyle("Fusion");
    QApplication app(argc, argv);
    QGuiApplication::styleHints()->setCursorFlashTime(0); // a blinking cursor would keep waking the processor
    QApplication::setApplicationName("kalky");
    QApplication::setApplicationDisplayName("Kalky");
    QApplication::setApplicationVersion(KALKY_VERSION);
    QApplication::setDesktopFileName("kalky");
    QApplication::setWindowIcon(QIcon::fromTheme("kalky", QIcon(":/kalky.png")));
    App::get().reload();
    Window w;
    w.show();
    const int r = app.exec();
    App::get().stop();
    return r;
}
