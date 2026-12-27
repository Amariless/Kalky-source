// Times the heavy actions on the real window, without a screen: bench SCENARIO...
// Run it in a throwaway HOME; tests/load.py fills one with a big history and rates.
// With the sampler loaded (SAMPLE_LATER=1) only the actions are sampled.
#include "../src/window.h"
#include <QtTest>
#include <QtWidgets>
#include <ctime>
#include <functional>

extern "C" __attribute__((weak)) void sampler_on();
extern "C" __attribute__((weak)) void sampler_off();

static double cpu() { timespec t; clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }

// Until everything asked for is calculated and painted. The probe is queued
// behind the page's own work, so its answer comes last.
static void settle()
{
    static QObject probe;
    for (int turn = 0; turn < 2; ++turn) {
        bool done = false;
        QCoreApplication::sendPostedEvents();
        QCoreApplication::processEvents();
        App::get().run(&probe, [] { return 0; }, [&](int) { done = true; });
        while (!done) QCoreApplication::processEvents(QEventLoop::WaitForMoreEvents);
        QCoreApplication::sendPostedEvents();
        QCoreApplication::processEvents();
    }
}
static void measure(const char *name, int times, const std::function<void(int)> &act, const std::function<void(int)> &before = {})
{
    QVector<double> wall, block;
    double used = 0;
    for (int i = 0; i < times; ++i) {
        if (before) { before(i); settle(); }
        if (sampler_on) sampler_on();
        const double c = cpu();
        QElapsedTimer t;
        t.start();
        act(i);
        block << t.nsecsElapsed() / 1e6;
        settle();
        wall << t.nsecsElapsed() / 1e6;
        used += cpu() - c;
        if (sampler_off) sampler_off();
    }
    std::sort(wall.begin(), wall.end());
    std::sort(block.begin(), block.end());
    printf("%-34s %4d x  median %8.2f  p95 %8.2f  max %8.2f  handler %8.2f  cpu each %8.2f ms\n", name, times,
           wall[wall.size() / 2], wall[wall.size() * 95 / 100], wall.last(), block[block.size() / 2], used / times);
    fflush(stdout);
}

int main(int argc, char **argv)
{
    if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM")) qputenv("QT_QPA_PLATFORM", "offscreen");
    qputenv("KALKY_NO_MOTION", "1");
    QApplication::setStyle("Fusion");
    QApplication app(argc, argv);
    app.setApplicationName("kalky");
    if (QFontDatabase::families().contains("Noto Sans")) app.setFont(QFont("Noto Sans", 10));
    QStringList what = app.arguments().mid(1);
    QSettings &s = *App::get().settings;
    s.setValue("welcomed", true);
    s.setValue("updates", false);
    s.setValue("mode", "basic");
    s.setValue("look", 0);
    App::get().reload();
    Window w;
    w.resize(what.contains("graph") ? QSize(1300, 740) : QSize(1000, 700));
    w.show();
    QTest::qWait(500); // what waits for the window
    auto page = [&] { return w.findChild<QStackedWidget *>()->currentWidget(); };
    auto *entry = w.findChild<CalcPage *>()->findChild<NumEdit *>();
    auto *list = w.findChild<QListWidget *>();
    auto *history = w.findChild<History *>();
    auto has = [&](const char *x) { return what.isEmpty() || what.contains(QLatin1String(x)); };

    if (has("typing")) {
        w.setMode(1);
        const QString part = "sqrt(12.5)*3+2^10/7-sin(30)+ln(5)*(4-1)+";
        QString all;
        while (all.size() < 400) all += part;
        measure("type a 400 character expression", 400, [&](int i) { QTest::keyClick(entry, all[i].toLatin1()); });
        entry->clear();
        settle();
        measure("type 1234567 again and again", 210, [&](int i) { if (i % 7 == 0) entry->clear(); QTest::keyClick(entry, char('1' + i % 7)); });
        measure("Enter on a new calculation", 60, [&](int) { QTest::keyClick(entry, Qt::Key_Return); }, [&](int i) { entry->setText(QString::number(i) + "*3+1"); });
    }
    if (has("modes")) {
        for (int m = 2; m < modes().size(); ++m) measure(qPrintable(QStringLiteral("first visit: ") + modes()[m].id), 1, [&](int) { w.setMode(m); });
        measure("change mode, seen before", 100, [&](int i) { w.setMode(i % int(modes().size())); });
    }
    if (has("history")) {
        printf("history: %d entries\n", int(history->items.size()));
        w.setMode(0);
        measure("open the history", 10, [&](int) { w.openPanel(0); }, [&](int) { w.openPanel(-1); });
        auto *search = list->parentWidget()->findChild<QLineEdit *>();
        const char *word = "12*3";
        measure("search in it, each letter", 24, [&](int i) { if (i % 4 == 0) search->clear(); search->insert(QString(QLatin1Char(word[i % 4]))); });
        search->clear();
        settle();
        measure("scroll it", 100, [&](int i) { list->verticalScrollBar()->setValue(i * 90); });
        measure("Enter with it open", 30, [&](int) { QTest::keyClick(entry, Qt::Key_Return); }, [&](int i) { entry->setText(QString::number(i) + "*3+7"); });
        measure("delete one entry", 20, [&](int) { history->remove(int(history->items.size()) / 2); });
        w.openPanel(-1);
    }
    if (has("graph")) {
        w.setMode(5);
        settle();
        auto edits = page()->findChildren<NumEdit *>();
        const char *f[] = {"sin(x)*x", "tan(x)", "x^3/20-x", "sqrt(abs(x))*cos(3x)"};
        for (int i = 0; i < 4; ++i) { edits[i]->parentWidget()->show(); edits[i]->setText(f[i]); }
        QTest::qWait(1200);
        QWidget *plot = nullptr;
        for (auto *c : page()->findChildren<QWidget *>()) if (c->cursor().shape() == Qt::CrossCursor) plot = c;
        const QPoint mid = plot->rect().center();
        auto move = [&](QPoint at, Qt::MouseButtons b) { QMouseEvent e(QEvent::MouseMove, at, plot->mapToGlobal(QPointF(at)), Qt::NoButton, b, {}); QApplication::sendEvent(plot, &e); };
        QTest::mousePress(plot, Qt::LeftButton, {}, mid);
        measure("drag four graphs", 120, [&](int i) { move(mid + QPoint(i, i / 3), Qt::LeftButton); });
        QTest::mouseRelease(plot, Qt::LeftButton, {}, mid);
        measure("point at four graphs", 120, [&](int i) { move(QPoint(100 + i * 5, 200), Qt::NoButton); });
        measure("zoom four graphs", 60, [&](int i) { QTest::keyClick(plot, i / 10 % 2 ? Qt::Key_Minus : Qt::Key_Plus); });
        measure("type a function", 60, [&](int i) { if (i % 6 == 0) edits[0]->clear(); QTest::keyClick(edits[0], "sin(x)"[i % 6]); });
    }
    if (has("convert")) {
        w.setMode(4);
        settle();
        auto boxes = page()->findChildren<QComboBox *>();
        auto *value = page()->findChild<NumEdit *>();
        auto soon = [&] { QTest::qWait(62); }; // its own pause before calculating
        measure("convert: type a digit (+62 ms)", 40, [&](int i) { if (i % 8 == 0) value->clear(); QTest::keyClick(value, char('1' + i % 8)); soon(); });
        measure("convert: change category (+62 ms)", boxes[0]->count() * 2, [&](int i) { boxes[0]->setCurrentIndex(i % boxes[0]->count()); soon(); });
    }
    if (has("stats")) {
        w.setMode(2);
        settle();
        auto *data = page()->findChild<QPlainTextEdit *>();
        QString t;
        for (int i = 0; i < 10000; ++i) t += QString::number((i * 7919) % 10007) + (i % 10 == 9 ? "\n" : " ");
        measure("statistics of 10,000 numbers", 4, [&](int) { data->setPlainText(t); QTest::qWait(62); }, [&](int) { data->clear(); });
        measure("type in 10,000 numbers", 10, [&](int) { data->insertPlainText("5"); QTest::qWait(62); });
    }
    if (has("equation")) {
        w.setMode(6);
        settle();
        auto *e = page()->findChild<NumEdit *>();
        const char *q[] = {"x^2-5x+6=0", "x^3-2x-5=0", "cos(x)=x", "e^x=3x"};
        measure("solve an equation (+62 ms)", 8, [&](int i) { e->setText(q[i % 4]); QTest::qWait(62); });
    }
    if (has("looks")) {
        w.setMode(1);
        settle();
        measure("change the look", 24, [&](int i) { s.setValue("look", (i + 1) % 4); App::get().reload(); });
        s.setValue("look", 0);
        App::get().reload();
        measure("change light and dark", 12, [&](int i) { s.setValue("theme", i % 2 ? "light" : "dark"); App::get().reload(); });
        measure("change the language", 12, [&](int i) { s.setValue("language", i % 2 ? "es" : "de"); App::get().reload(); });
        measure("resize the window", 60, [&](int i) { w.resize(1000 - i * 8, 700 - i * 2); });
    }
    App::get().stop();
    return 0;
}
