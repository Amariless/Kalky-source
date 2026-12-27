// Drives the real window with the keyboard and mouse, without a screen.
// ui [folder [language]]: also saves pictures of every mode and look there.
// ui folder language currency: only downloads the currency rates and shows what came out.
#include "../src/window.h"
#include <QtTest>
#include <QtWidgets>

static int failures = 0;
#define CHECK(what, got, want) do { const QString g_ = (got), w_ = (want); if (g_ != w_) { ++failures; printf("FAIL %s: got [%s], want [%s]\n", what, qPrintable(g_), qPrintable(w_)); } } while (0)

int main(int argc, char **argv)
{
    QTemporaryDir home;
    qputenv("XDG_CONFIG_HOME", home.path().toUtf8());
    qputenv("XDG_DATA_HOME", home.path().toUtf8());
    qputenv("HOME", home.path().toUtf8());
    qputenv("KALKY_NO_MOTION", "1");
    if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM")) qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication::setStyle("Fusion");
    QApplication app(argc, argv);
    app.setApplicationName("kalky");
    if (const QStringList f = QFontDatabase::families(); f.contains("Noto Sans")) app.setFont(QFont("Noto Sans", 10));
    const QString out = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QString();
    const QString lang = argc > 2 ? argv[2] : "es";
    QSettings &s = *App::get().settings;
    s.setValue("language", lang);
    s.setValue("numbers", "comma");
    s.setValue("theme", "light");
    s.setValue("updates", false);
    App::get().reload();
    Window w;
    w.show();
    auto shot = [&](const QString &name) { if (!out.isEmpty()) { QTest::qWait(120); w.grab().save(out + u'/' + name + ".png"); } };
    shot("welcome");
    for (auto *b : w.findChildren<QPushButton *>()) if (b->isDefault()) { b->click(); break; }
    QTest::qWait(300);
    if (argc > 3) {
        s.setValue("category", "Currency");
        s.setValue("units/Currency", QStringList{"USD", "EUR"});
        w.setMode(4);
        auto *page = w.findChild<QStackedWidget *>()->currentWidget();
        page->findChild<NumEdit *>()->setText("1000");
        QTest::qWait(6000);
        shot("currency");
        for (auto *l : page->findChildren<QLabel *>()) if (l->isVisible()) printf("%s\n", qPrintable(l->text()));
        printf("1000 USD = %s EUR, %d currencies\n", qPrintable(page->findChild<ResultLabel *>()->copyText()), page->findChildren<QComboBox *>()[1]->count());
        fflush(stdout);
        App::get().stop();
        return 0;
    }
    auto *entry = w.findChild<CalcPage *>()->findChild<NumEdit *>();
    auto *result = w.findChild<CalcPage *>()->findChild<ResultLabel *>();
    auto keys = [&](const char *k) { QTest::keyClicks(entry, k); QTest::qWait(150); };
    auto enter = [&] { QTest::keyClick(entry, Qt::Key_Return); QTest::qWait(150); };
    auto clear = [&] { QTest::keyClick(entry, Qt::Key_Escape); };

    keys("0.1+0.2");
    CHECK("point key writes the decimal comma", entry->text(), "0,1+0,2");
    CHECK("live result", result->copyText(), "0,3");
    enter();
    CHECK("committed", result->copyText(), "0,3");
    keys("*3");
    CHECK("an operator goes on from the result", entry->text(), "Ans×3");
    enter();
    CHECK("exact", result->copyText(), "0,9");
    keys("1/3"); enter();
    CHECK("a digit starts anew", entry->text(), "1÷3");
    keys("*3"); enter();
    CHECK("a third times three", result->copyText(), "1");
    keys("50+10%"); enter();
    CHECK("per cent", result->copyText(), "55");
    keys("1/0"); enter();
    CHECK("error keeps the text", entry->text(), "1÷0");
    CHECK("error is not copied", result->copyText(), "");
    clear();
    QGuiApplication::clipboard()->setText("$1.234,50 + 1.000");
    QTest::keyClick(entry, Qt::Key_V, Qt::ControlModifier); QTest::qWait(150);
    CHECK("paste", entry->text(), "1234,50 + 1000");
    CHECK("paste value", result->copyText(), "2234,5");
    clear();
    QTest::keyClick(entry, Qt::Key_Up); QTest::qWait(150);
    CHECK("up brings the last one", entry->text(), "50+10%");
    clear();
    auto press = [&](const char *t) { for (Key *k : w.findChild<CalcPage *>()->findChildren<Key *>()) if (k->isVisible() && k->text() == QString::fromUtf8(t)) { QTest::mouseClick(k, Qt::LeftButton); return; } ++failures; printf("no key %s", t); };
    for (const char *k : {"√", "1", "6", ")", "×", "2", "="}) press(k);
    QTest::qWait(200);
    CHECK("keys on screen", result->copyText(), "8");
    keys("12345678.9*1000"); enter();
    shot("basic");
    clear();
    w.setMode(1);
    keys("sin(30)+ln(e^2)"); QTest::qWait(100);
    CHECK("degrees by default", result->copyText(), "2,5");
    enter();
    keys("sqrt(2)/3"); enter();
    shot("sci");
    w.resize(860, 520); w.openPanel(0); shot("sci-wide");
    w.openPanel(-1); w.resize(430, 610);
    w.openPanel(1); shot("functions"); w.openPanel(0); shot("history"); w.openPanel(-1);
    keys("2+*3"); enter(); shot("error"); clear();

    auto label = [&](int mode) { return QString::fromLatin1(modes()[mode].id); };
    auto top = [&] { return w.findChild<QStackedWidget *>()->currentWidget(); };
    w.setMode(2); top()->findChild<QPlainTextEdit *>()->setPlainText("4 8 15 16 23 42"); QTest::qWait(300); shot(label(2));
    w.setMode(3); { auto *e = top()->findChild<NumEdit *>(); QTest::keyClicks(e, "255 and 15 << 4"); QTest::qWait(100); shot(label(3)); }
    w.setMode(4); QTest::qWait(300); shot(label(4));
    { auto *e = top()->findChild<NumEdit *>(); e->setText("2,5"); QTest::qWait(300); CHECK("mm to cm", top()->findChild<ResultLabel *>()->copyText(), "0,25"); }
    w.setMode(5); { auto e = top()->findChildren<NumEdit *>(); e[0]->setText("x²−3"); e[1]->parentWidget()->show(); e[1]->setText("tan(x)"); QTest::qWait(200); shot(label(5));
        // Asymptotes, steps, vertical starts and curves that leave the picture.
        const QStringList hard{"1/x", "floor(x)", "sqrt(x)−ln(x)", "tan(5x)"}, big{"x^9", "gamma(x)", "abs(x)", "x sin(1/x)"}, was{e[0]->text(), e[1]->text()};
        for (const auto &l : {hard, big}) { for (int i = 0; i < 4; ++i) { e[i]->parentWidget()->show(); e[i]->setText(l[i]); } QTest::qWait(100); shot(l == hard ? "graph-hard" : "graph-big"); }
        for (int i = 0; i < 4; ++i) { e[i]->setText(was.value(i)); if (i > 1) e[i]->parentWidget()->hide(); } }
    w.setMode(6); { auto *e = top()->findChild<NumEdit *>(); e->setText("x²−5x+6=0"); QTest::qWait(700);
        QStringList r; for (auto *x : top()->findChildren<ResultRow *>()) r << x->accessibleName(); CHECK("equation", r.join(u';'), "x = 2;x = 3"); shot(label(6));
        top()->findChild<QComboBox *>()->setCurrentIndex(2); QTest::qWait(100); auto c = top()->findChildren<NumEdit *>();
        const char *v[] = {"2", "1", "-1", "8", "-3", "-1", "2", "-11", "-2", "1", "2", "-3"}; int i = 0;
        for (auto *x : c) if (x->isVisible() && i < 12) x->setText(v[i++]);
        QTest::qWait(300);
        r.clear();
        for (auto *x : top()->findChildren<ResultRow *>()) r << x->accessibleName(); CHECK("system", r.join(u';'), "x = 2;y = 3;z = −1"); shot("system"); }
    w.setMode(7); { int i = 1; for (auto *x : top()->findChildren<NumEdit *>()) x->setText(QString::number(i++)); QTest::qWait(300); shot(label(7)); }
    w.setMode(8); QTest::qWait(300); shot(label(8));
    { QStringList r; for (auto *x : top()->findChildren<ResultRow *>()) if (x->isVisible()) r << x->accessibleName().section(u' ', -1);
      CHECK("tip", r.join(u';'), "27,50;55,00;5,00");
      top()->findChild<QComboBox *>()->setCurrentIndex(4); QTest::qWait(300); r.clear(); for (auto *x : top()->findChildren<ResultRow *>()) if (x->isVisible()) r << x->accessibleName().section(u' ', -1);
      CHECK("loan", r.join(u';'), "193,33;11.599,68;1.599,68"); shot("loan"); }
    w.setMode(9); { auto d = top()->findChildren<QDateEdit *>(); d[0]->setDate({2024, 1, 31}); d[1]->setDate({2024, 3, 1}); QTest::qWait(200); shot(label(9)); }
    w.showSettings(); shot("settings");
    for (const char *theme : {"light", "dark"})
        for (int l = 0; l < 4; ++l) {
            if (l && !strcmp(theme, "dark")) continue;
            s.setValue("look", l); s.setValue("theme", theme); App::get().reload();
            w.setMode(0); clear(); keys("1234.5*2"); enter(); shot(QStringLiteral("look-%1-%2-basic").arg(theme).arg(l));
            w.setMode(1); keys("2^200"); enter(); shot(QStringLiteral("look-%1-%2-sci").arg(theme).arg(l));
        }
    { // the title bar
        auto named = [&](const QString &t) { for (auto *b : w.findChildren<QAbstractButton *>()) if (b->accessibleName() == t && b->isVisible() && b->width() == 34) return b; return static_cast<QAbstractButton *>(nullptr); };
        auto *big = named(T("Maximize"));
        if (!big) { ++failures; printf("no maximize button\n"); }
        else {
            QTest::mouseClick(big, Qt::LeftButton); QTest::qWait(100);
            CHECK("maximized", w.isMaximized() ? "yes" : "no", "yes"); CHECK("its button", big->accessibleName(), T("Restore the window")); shot("maximized");
            QTest::mouseClick(big, Qt::LeftButton); QTest::qWait(100);
            CHECK("restored", w.isMaximized() ? "yes" : "no", "no");
            QTest::mouseDClick(w.menuWidget(), Qt::LeftButton, {}, {w.width() - 220, 20}); QTest::qWait(100);
            CHECK("double click", w.isMaximized() ? "yes" : "no", "yes"); w.showNormal(); QTest::qWait(100);
        }
    }
    w.setMode(8); shot("dark-money"); w.setMode(5); shot("dark-graph");
    // Every text must fit: nothing wider than the smallest window.
    w.resize(390, 430); QTest::qWait(100);
    for (int m = 0; m < modes().size(); ++m) { w.setMode(m); QTest::qWait(60); if (w.width() > 390) { ++failures; printf("mode %d needs %d px\n", m, w.width()); } shot("small-" + label(m));
        for (auto *b : w.menuWidget()->findChildren<QToolButton *>()) if (b->isVisible() && b->width() < b->minimumSizeHint().width() && !b->text().isEmpty()) { ++failures; printf("mode %d: its name is cut\n", m); } }
    w.resize(430, 610);
    // A result keeps its value when degrees become radians.
    auto *history = w.findChild<History *>();
    auto useFirst = [&] { w.openPanel(0); auto *l = w.findChild<QListWidget *>(); QTest::qWait(50); QTest::mouseClick(l->viewport(), Qt::LeftButton, {}, l->visualItemRect(l->item(0)).center()); w.openPanel(-1); QTest::qWait(150); };
    w.setMode(1);
    App::get().setAngle(calc::Angle::Deg); clear(); keys("sin(20)"); enter();
    CHECK("sine in degrees", result->copyText(), "0,34202014332567");
    App::get().setAngle(calc::Angle::Rad); clear(); useFirst();
    CHECK("reused in radians", result->copyText(), "0,34202014332567");
    App::get().setAngle(calc::Angle::Deg); clear();
    // Ans is what was calculated, whatever happens to the history.
    keys("3+4"); enter(); history->remove(int(history->items.size()) - 1);
    keys("+1"); enter();
    CHECK("Ans", result->copyText(), "8");
    CHECK("Ans in the history", history->items.last().expr, "7+1");
    // Other separators: the same numbers and arguments.
    keys("max(1.5;2)"); s.setValue("numbers", "point"); App::get().reload(); QTest::qWait(150);
    CHECK("now with a point", entry->text(), "max(1.5;2)");
    clear(); keys("max(1.5,1.2)"); s.setValue("numbers", "comma"); App::get().reload(); QTest::qWait(150);
    CHECK("now with a comma", entry->text(), "max(1,5;1,2)");
    CHECK("same value", result->copyText(), "1,5");
    enter(); s.setValue("numbers", "point"); App::get().reload();
    CHECK("a finished result too", result->copyText(), "1.5");
    s.setValue("numbers", "comma"); App::get().reload();
    // Something slow lets go at once.
    clear(); keys("99999!/99998!+88888!/88887!+77777!/77776!"); QTest::keyClick(entry, Qt::Key_Return); QTest::qWait(30); clear();
    keys("2+2");
    { QElapsedTimer t; t.start(); while (result->copyText() != u"4" && t.elapsed() < 9000) QTest::qWait(10); CHECK("not kept waiting", t.elapsed() < 1500 ? "yes" : QString::number(t.elapsed()), "yes"); }
    w.setMode(2); top()->findChild<QPlainTextEdit *>()->setPlainText("sin(30) 1,5"); QTest::qWait(300);
    CHECK("statistics in degrees", top()->findChildren<ResultRow *>()[1]->accessibleName().section(u' ', -1), "2");
    w.setMode(6); top()->findChild<QComboBox *>()->setCurrentIndex(0);
    auto solve = [&](const char *t) { top()->findChild<NumEdit *>()->setText(QString::fromUtf8(t)); QTest::qWait(900); QStringList r; for (auto *x : top()->findChildren<ResultRow *>()) r << x->accessibleName(); return r.join(u';'); };
    CHECK("a sine without x", solve("sin(30)*x=100"), "x = 200");
    CHECK("no Ans in equations", solve("x=Ans+1"), "");
    // Another angle unit: another result.
    w.setMode(1); clear(); keys("sin(20)"); enter(); App::get().setAngle(calc::Angle::Rad); QTest::qWait(150);
    CHECK("the unit changes a finished result", result->copyText(), "0,91294525072763");
    App::get().setAngle(calc::Angle::Deg);
    auto paste = [&](const char *t, const char *numbers) { s.setValue("numbers", numbers); App::get().reload(); clear(); QGuiApplication::clipboard()->setText(t); QTest::keyClick(entry, Qt::Key_V, Qt::ControlModifier); return entry->text(); };
    CHECK("paste arguments", paste("max(1,2)", "point"), "max(1;2)");
    CHECK("paste foreign arguments", paste("max(1.5,2)", "comma"), "max(1,5;2)");
    CHECK("paste own arguments", paste("max(1,5;2)", "comma"), "max(1,5;2)");
    CHECK("paste a list", paste("1,2,3", "point"), "1,2,3");
    CHECK("paste thousands", paste("1,234,567.8", "comma"), "1234567,8");
    CHECK("paste thousands alone", paste("1.234.567", "comma"), "1234567");
    clear();
    w.setMode(2); { auto *d = top()->findChild<QPlainTextEdit *>(); d->clear(); QGuiApplication::clipboard()->setText("1.234\n2.500 7,5"); d->paste(); CHECK("paste data", d->toPlainText(), "1234\n2500 7,5"); }
    // From the settings, the panel goes back to the calculator.
    w.setMode(0); clear(); keys("6*7"); enter(); clear(); w.showSettings(); useFirst();
    CHECK("history over the settings", entry->text(), "42");
    CHECK("the calculator is shown", entry->isVisible() ? "yes" : "no", "yes");
    // Two windows share the file, and turning the history off empties it.
    { History other(nullptr); const auto n = other.items.size(); other.add({"5+5", calc::evaluate("5+5", u'.', calc::Angle::Rad), {}}); history->remove(0);
      CHECK("two windows", QString::number(History(nullptr).items.size()), QString::number(n)); }
    w.showSettings();
    for (auto *c : w.findChildren<QCheckBox *>()) if (c->text() == T("Keep the history when closing")) { c->click(); CHECK("history off", QString::number(History(nullptr).items.size()), "0"); c->click(); }
    CHECK("history on again", QString::number(History(nullptr).items.size()), QString::number(history->items.size()));
    // The settings page is made again in the new language.
    w.showSettings();
    s.setValue("language", lang == u"fr" ? "it" : "fr"); App::get().reload(); QTest::qWait(150);
    { bool found = false; for (auto *l : w.findChildren<QLabel *>()) found = found || l->text() == (lang == u"fr" ? u"Impostazioni" : u"Réglages"); CHECK("settings in the new language", found ? "yes" : "no", "yes"); }
    s.setValue("language", lang); App::get().reload(); QTest::qWait(150);
    { Window again; again.show(); QTest::qWait(100);
      CHECK("history survives", QString::number(w.findChild<History *>()->items.size()), QString::number(again.findChild<History *>()->items.size())); }
    printf("%d failures\n", failures);
    fflush(stdout);
    App::get().stop();
    return failures != 0;
}
