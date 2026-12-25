#include "pages.h"
#include <QtWidgets>

using namespace calc;

// ---- history --------------------------------------------------------------------

static QJsonArray pack(const Dec &d) { return {d.neg, d.more, QString::fromLatin1(d.digits.left(1000)), double(d.exp)}; }
static Dec unpack(const QJsonArray &a)
{
    Dec d;
    if (a.size() < 4) return d;
    d.neg = a[0].toBool();
    d.more = a[1].toBool();
    d.digits = a[2].toString().toLatin1();
    d.exp = long(a[3].toDouble());
    for (char c : std::as_const(d.digits)) if (c < '0' || c > '9') return {};
    return d;
}
static QByteArray toLine(const Entry &e)
{
    QJsonObject o{{"e", e.expr}, {"a", int(e.angle)}, {"r", pack(e.value.re)}, {"c", e.value.canon}};
    if (!e.value.im.zero()) o["i"] = pack(e.value.im);
    if (!e.value.fraction.isEmpty()) o["f"] = e.value.fraction;
    return QJsonDocument(o).toJson(QJsonDocument::Compact) + '\n';
}

History::History(QObject *parent) : QObject(parent)
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    m_path = dir + QStringLiteral("/history.jsonl");
    QFile f(m_path);
    if (!f.open(QIODevice::ReadOnly)) return;
    while (!f.atEnd()) {
        const QJsonObject o = QJsonDocument::fromJson(f.readLine()).object();
        if (!o.contains("e")) continue;
        Entry e;
        e.expr = o["e"].toString();
        e.angle = Angle(std::clamp(o["a"].toInt(), 0, 2));
        e.value.re = unpack(o["r"].toArray());
        e.value.im = unpack(o["i"].toArray());
        e.value.canon = o["c"].toString();
        e.value.fraction = o["f"].toString();
        // The canon goes to the engine: only what the engine itself writes.
        static const QRegularExpression safe(QStringLiteral("^[-+*/^(),.0-9A-Za-z \\[\\]]*$"));
        if (!safe.match(e.value.canon).hasMatch()) e.value.canon.clear();
        items.push_back(e);
    }
    f.close();
    if (items.size() > 1200) { // trim now and then
        items = items.mid(items.size() - 1000);
        edit([](QList<QByteArray> &l) { l = l.mid(std::max<qsizetype>(0, l.size() - 1000)); });
    }
}
static bool kept() { return App::get().settings->value("keepHistory", true).toBool(); }
void History::add(const Entry &e)
{
    items.push_back(e);
    QFile f(m_path);
    if (kept() && f.open(QIODevice::Append)) f.write(toLine(e));
    Q_EMIT changed();
}
void History::remove(int i)
{
    if (i < 0 || i >= items.size()) return;
    const QByteArray line = toLine(items.takeAt(i));
    edit([&](QList<QByteArray> &l) { if (const auto at = l.lastIndexOf(line); at >= 0) l.removeAt(at); });
    Q_EMIT changed();
}
void History::clear()
{
    items.clear();
    edit([](QList<QByteArray> &l) { l.clear(); });
    Q_EMIT changed();
}
void History::keep(bool on)
{
    edit([&](QList<QByteArray> &l) {
        l.clear();
        if (on) for (const Entry &e : std::as_const(items)) l << toLine(e);
    });
}
// Works on what the file says now: another window may have written to it.
void History::edit(const std::function<void(QList<QByteArray> &)> &change)
{
    QList<QByteArray> lines;
    if (QFile f(m_path); f.open(QIODevice::ReadOnly)) while (!f.atEnd()) lines << f.readLine();
    change(lines);
    QSaveFile f(m_path);
    if (!f.open(QIODevice::WriteOnly)) return;
    for (const QByteArray &l : std::as_const(lines)) f.write(l);
    f.commit();
}
QString History::localExpr(const Entry &e) { return relocalize(e.expr, u'.', App::get().decimal()); }

// ---- calculator --------------------------------------------------------------------

namespace {
class Screen : public QWidget
{
public:
    using QWidget::QWidget;
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const Look &l = look();
        const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        if (l.kind == Look::Native) {
            p.setPen(QPen(l.line, 1));
            p.setBrush(l.display);
            p.drawRoundedRect(r, 8, 8);
            return;
        }
        // A window cut in the body: dark rim, and glass a little darker on top.
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, l.dark ? 130 : 200));
        p.drawRoundedRect(r, 6, 6);
        QLinearGradient g(0, 0, 0, height());
        g.setColorAt(0, l.display.darker(l.kind == Look::Pocket ? 114 : 125));
        g.setColorAt(0.25, l.display);
        g.setColorAt(1, l.display);
        p.setBrush(g);
        p.drawRoundedRect(r.adjusted(3, 3, -3, -3), 4, 4);
    }
};
} // namespace

Key *CalcPage::key(const QString &label, Key::Role r, const QString &insert, const char *name)
{
    auto *k = new Key(label, r);
    k->insert = insert;
    if (name) { k->setAccessibleName(T(name)); k->setToolTip(T(name)); k->setProperty("name", QByteArray(name)); }
    connect(k, &QAbstractButton::clicked, this, [this, k] { press(k); });
    m_all.push_back(k);
    return k;
}

CalcPage::CalcPage(History *h, QWidget *parent) : Page(parent), m_history(h)
{
    auto *box = new QVBoxLayout(this);
    box->setContentsMargins(10, 4, 10, 10);
    box->setSpacing(8);

    auto *display = new Screen;
    auto *d = new QVBoxLayout(display);
    d->setContentsMargins(12, 8, 12, 8);
    d->setSpacing(0);
    auto *top = new QHBoxLayout;
    m_angle = new QToolButton;
    m_angle->setFocusPolicy(Qt::TabFocus);
    connect(m_angle, &QAbstractButton::clicked, this, [] { App::get().setAngle(Angle((int(App::get().angle) + 1) % 3)); });
    m_entry = new NumEdit;
    m_entry->setAlignment(Qt::AlignRight);
    m_entry->installEventFilter(this);
    top->addWidget(m_angle);
    top->addWidget(m_entry, 1);
    d->addLayout(top);
    m_result = new ResultLabel;
    d->addWidget(m_result);
    box->addWidget(display);

    auto *area = new QWidget;
    m_keys = new QBoxLayout(QBoxLayout::TopToBottom, area);
    m_keys->setContentsMargins(0, 0, 0, 0);
    m_keys->setSpacing(6);
    m_fnBox = new QWidget;
    m_fnGrid = new QGridLayout(m_fnBox);
    m_fnGrid->setContentsMargins(0, 0, 0, 0);
    m_fnGrid->setSpacing(2);
    const auto F = Key::Function;
    m_inv = key("Inv", F, {}, "Inverse functions");
    m_hyp = key("Hyp", F, {}, "Hyperbolic functions");
    m_inv->setCheckable(true);
    m_hyp->setCheckable(true);
    m_fn = {m_inv, m_hyp, key("sin", F, "sin("), key("cos", F, "cos("), key("tan", F, "tan("), key("π", F, "π"),
            key("xʸ", F, "^", "Power"), key("ʸ√x", F, "root(", "Root: number; degree"), key("∛", F, "∛(", "Cube root"),
            key("ln", F, "ln(", "Natural logarithm"), key("log", F, "log(", "Logarithm: number; base (10)"), key("e", F, "ℯ"),
            key("x³", F, "³", "Cube"), key("1/x", F, "^−1", "Reciprocal"), key("|x|", F, "abs(", "Absolute value"),
            key("n!", F, "!", "Factorial"), key("log₂", F, "log2(", "Logarithm in base 2"), key("mod", F, " mod ", "Remainder"),
            key("nCr", F, "nCr(", "Combinations: total; chosen"), key("nPr", F, "nPr(", "Permutations: total; chosen"),
            key("i", F, "i", "Imaginary unit"), key(";", F, ";", "Separates values"),
            key("Ans", F, "Ans", "Last result"), key("ƒ…", F, {}, "All functions and constants")};
    for (Key *k : std::as_const(m_fn)) k->scale = 0.9;
    m_keys->addWidget(m_fnBox, 4);

    auto *padBox = new QWidget;
    auto *g = new QGridLayout(padBox);
    g->setContentsMargins(0, 0, 0, 0);
    g->setSpacing(2);
    const auto O = Key::Operator;
    const auto D = Key::Digit;
    auto *clear = key("C", Key::Clear, {}, "Clear");
    auto *back = key("⌫", O, {}, "Delete the last character");
    auto *eq = key("=", Key::Equals, {}, "Calculate");
    auto *dec = key(".", D, ".", "Decimal separator");
    dec->setObjectName("decimal");
    QVector<Key *> pad{clear, key("(", O, "("), key(")", O, ")"), back,
        key("x²", O, "²", "Square"), key("√", O, "√(", "Square root"), key("%", O, "%", "Per cent"), key("÷", O, "÷", "Divide"),
        key("7", D, "7"), key("8", D, "8"), key("9", D, "9"), key("×", O, "×", "Multiply"),
        key("4", D, "4"), key("5", D, "5"), key("6", D, "6"), key("−", O, "−", "Subtract"),
        key("1", D, "1"), key("2", D, "2"), key("3", D, "3"), key("+", O, "+", "Add"),
        key("0", D, "0"), dec, key("EXP", D, "E", "Times ten to the power of"), eq};
    for (int i = 0; i < pad.size(); ++i) g->addWidget(pad[i], i / 4, i % 4);
    pad[22]->scale = 0.7;
    for (int i : {7, 11, 15, 19, 23}) pad[i]->scale = 1.25;
    m_keys->addWidget(padBox, 6);
    box->addWidget(area, 1);

    m_wait = new QTimer(this);
    m_wait->setSingleShot(true);
    m_wait->setInterval(400);
    connect(m_wait, &QTimer::timeout, this, [this] { m_result->set(T("Calculating…"), {}, true, true); });
    connect(m_entry, &QLineEdit::textChanged, this, [this] { m_committed = false; live(); });
    connect(m_entry, &QLineEdit::returnPressed, this, &CalcPage::commit);
    connect(m_inv, &QAbstractButton::toggled, this, &CalcPage::relabel);
    connect(m_hyp, &QAbstractButton::toggled, this, &CalcPage::relabel);
    auto style = [this, dec] {
        const Look &l = look();
        m_entry->setStyleSheet(QStringLiteral("QLineEdit,QLineEdit:focus{border:0;padding:2px;background:transparent;color:%1;font-size:20px;"
            "selection-background-color:%2;selection-color:%3}").arg(l.onDisplay.name(), l.accent.name(), l.onAccent.name()));
        m_angle->setStyleSheet(QStringLiteral("QToolButton{color:%1;padding:3px 6px;font-size:13px}QToolButton:hover{color:%2;background:transparent;text-decoration:underline}"
            "QToolButton:focus{border:1px solid %1;padding:3px 6px}").arg(l.dimDisplay.name(), l.onDisplay.name()));
        update();
    };
    connect(&App::get(), &App::lookChanged, this, style);
    auto numbers = [this, dec] {
        dec->setText(App::get().decimal());
        dec->insert = App::get().decimal();
        if (m_committed) show(m_last.value, false); else live();
    };
    connect(&App::get(), &App::formatChanged, this, numbers);
    auto angle = [this] {
        static const char *const names[] = {"Degrees", "Radians", "Gradians"};
        static const char *const shorts[] = {"deg", "rad", "grad"};
        const int a = int(App::get().angle);
        m_angle->setText(QString::fromLatin1(shorts[a]));
        m_angle->setAccessibleName(T("Angles in") + u' ' + T(names[a]));
        m_angle->setToolTip(T("Angles in") + u' ' + T(names[a]).toLower() + QStringLiteral(" (F8)"));
        live();
    };
    connect(&App::get(), &App::angleChanged, this, [this, angle] { m_committed = false; angle(); });
    connect(&App::get(), &App::languageChanged, this, [this, angle] {
        for (Key *k : std::as_const(m_all))
            if (const QByteArray n = k->property("name").toByteArray(); !n.isEmpty()) { k->setAccessibleName(T(n)); k->setToolTip(T(n)); }
        m_entry->setAccessibleName(T("Calculation"));
        angle();
    });
    m_entry->setAccessibleName(T("Calculation"));
    style();
    numbers();
    angle();
    setScientific(false);
}

void CalcPage::setScientific(bool on)
{
    m_sci = on;
    m_fnBox->setVisible(on);
    m_angle->setVisible(on);
    arrange();
}

void CalcPage::arrange()
{
    const bool wide = m_sci && width() >= 620;
    if (wide == m_wide && m_fnGrid->count()) return;
    m_wide = wide;
    while (m_fnGrid->count()) delete m_fnGrid->takeAt(0);
    const int cols = wide ? 4 : 6;
    for (int i = 0; i < m_fn.size(); ++i) m_fnGrid->addWidget(m_fn[i], i / cols, i % cols);
    for (int c = 0; c < 6; ++c) m_fnGrid->setColumnStretch(c, c < cols);
    for (int r = 0; r < 6; ++r) m_fnGrid->setRowStretch(r, r < 24 / cols);
    m_keys->setDirection(wide ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
    m_keys->setStretch(0, wide ? 1 : 5);
    m_keys->setStretch(1, wide ? 1 : 9);
}
void CalcPage::resizeEvent(QResizeEvent *) { arrange(); }

void CalcPage::relabel()
{
    const bool inv = m_inv->isChecked(), hyp = m_hyp->isChecked();
    static const char *const base[] = {"sin", "cos", "tan"};
    for (int i = 0; i < 3; ++i) {
        const QString f = (inv ? "a" : "") + QString::fromLatin1(base[i]) + (hyp ? "h" : "");
        m_fn[2 + i]->setText(f);
        m_fn[2 + i]->setAccessibleName(f);
        m_fn[2 + i]->insert = f + u'(';
    }
    m_fn[9]->setText(inv ? "eˣ" : "ln");
    m_fn[9]->insert = inv ? "ℯ^(" : "ln(";
    m_fn[10]->setText(inv ? "10ˣ" : "log");
    m_fn[10]->insert = inv ? "10^(" : "log(";
}

void CalcPage::activate() { m_entry->setFocus(); }

void CalcPage::setText(const QString &t)
{
    m_committed = false;
    m_entry->setText(t);
}

// After a result, an operator goes on from it and anything else starts anew.
void CalcPage::beforeTyping(const QString &s)
{
    m_back = -1;
    if (!m_committed || s.isEmpty()) return;
    m_committed = false;
    static const QString goesOn = QStringLiteral("+-−*×/÷^%!²³");
    const bool on = goesOn.contains(s[0]) || s.startsWith(u" mod");
    QSignalBlocker b(m_entry);
    m_entry->setText(on ? QStringLiteral("Ans") : QString());
}

void CalcPage::press(Key *k)
{
    if (k->role == Key::Equals) commit();
    else if (k->role == Key::Clear) { m_committed = false; m_entry->clear(); }
    else if (k == m_inv || k == m_hyp) return;
    else if (k == m_fn.last()) Q_EMIT wantFunctions();
    else if (k->text() == u"⌫") { m_committed = false; m_entry->backspace(); }
    else { beforeTyping(k->insert); m_entry->type(k->insert); }
    if (!k->hasFocus()) m_entry->setFocus();
}

bool CalcPage::insertText(const QString &t)
{
    beforeTyping(t);
    m_entry->type(t);
    m_entry->setFocus();
    return true;
}

// The number when it is exact and short; otherwise the calculation, so no digit
// is lost. If that means something else now (degrees, radians), its digits.
static QString reuse(const Entry &e)
{
    static const QRegularExpression turns(QStringLiteral("sin|cos|tan"), QRegularExpression::CaseInsensitiveOption);
    const bool shortExact = !e.value.re.more && !e.value.im.more && e.value.im.zero() && e.value.re.digits.size() <= 20;
    const bool same = e.angle == App::get().angle || !e.expr.contains(turns);
    if (!shortExact && same && e.expr.size() < 200) return u'(' + e.expr + u')';
    const QString t = plain(e.value, Format{u'.', {}, 50, Format::Auto}).replace(u'-', u'−');
    return t.startsWith(u'−') || t.contains(u'i') ? u'(' + t + u')' : t;
}

void CalcPage::useEntry(const Entry &e) { insertText(relocalize(reuse(e), u'.', App::get().decimal())); }

bool CalcPage::eventFilter(QObject *o, QEvent *ev)
{
    // Escape clears here before it closes anything.
    if (o == m_entry && ev->type() == QEvent::ShortcutOverride && static_cast<QKeyEvent *>(ev)->key() == Qt::Key_Escape
        && !m_entry->text().isEmpty()) { ev->accept(); return true; }
    if (o != m_entry || ev->type() != QEvent::KeyPress) return Page::eventFilter(o, ev);
    auto *e = static_cast<QKeyEvent *>(ev);
    if (e->key() == Qt::Key_Escape) {
        if (m_entry->text().isEmpty()) return false;
        m_committed = false;
        m_entry->clear();
        return true;
    }
    if (e->key() == Qt::Key_Equal && !(e->modifiers() & Qt::ControlModifier)) { commit(); return true; }
    if (e->matches(QKeySequence::Copy) && !m_entry->hasSelectedText()) { m_result->copy(); return true; }
    if (e->matches(QKeySequence::Paste)) { beforeTyping(QStringLiteral("0")); return false; }
    if ((e->key() == Qt::Key_Up || e->key() == Qt::Key_Down) && !e->modifiers().testFlag(Qt::ShiftModifier)) {
        const int n = int(m_history->items.size());
        if (m_back < 0) m_draft = m_entry->text();
        const int to = std::clamp(m_back + (e->key() == Qt::Key_Up ? 1 : -1), -1, n - 1);
        if (to != m_back) {
            m_committed = false;
            m_entry->setText(to < 0 ? m_draft : History::localExpr(m_history->items[n - 1 - to]));
            m_back = to;
        }
        return true;
    }
    const QString t = e->text();
    if (e->key() == Qt::Key_Backspace || e->key() == Qt::Key_Left || e->key() == Qt::Key_Right || e->key() == Qt::Key_Home) m_committed = false;
    else if (!t.isEmpty() && t[0].isPrint() && !(e->modifiers() & (Qt::ControlModifier | Qt::AltModifier))) {
        beforeTyping(t);
        static const QHash<QString, QString> same{{"*", "×"}, {"/", "÷"}, {"-", "−"}};
        QString ins = same.value(t, t);
        if (t == u"." || t == u",") ins = App::get().decimal();
        for (Key *k : std::as_const(m_all)) if (k->insert == ins && k->isVisible()) { k->flash(); break; }
    }
    return false;
}

void CalcPage::show(const Value &v, bool dim)
{
    m_result->setValue(v, App::get().format, dim);
    QString fraction = v.fraction;
    m_result->setNote(fraction.isEmpty() ? QString() : QStringLiteral("= ") + fraction.replace(u'-', u'−'));
}

void CalcPage::live()
{
    if (m_committed) return;
    m_busy = false; // the text changed while Enter was calculating
    m_wait->stop();
    const QString text = m_entry->text();
    if (text.trimmed().isEmpty()) {
        App::get().cancel(this);
        m_result->set(QStringLiteral("0"), {}, true);
        m_result->setNote({});
        return;
    }
    const QChar dec = App::get().decimal();
    const Angle a = App::get().angle;
    const QString ans = m_last.value.canon;
    App::get().run(this, [=] { return evaluate(text, dec, a, ans, 700); }, [=, this](Value v) {
        if (v.ok() || v.err == Err::DivZero || v.err == Err::Domain || v.err == Err::TooBig) show(v, true);
        else { m_result->set({}, {}, true); m_result->setNote({}); } // still being written
    });
}

void CalcPage::commit()
{
    const QString text = m_entry->text().trimmed();
    if (text.isEmpty() || m_busy) return;
    if (m_committed && !text.contains(u"ans", Qt::CaseInsensitive)) return;
    m_busy = true;
    m_wait->start();
    const QChar dec = App::get().decimal();
    const Angle a = App::get().angle;
    const QString ans = m_last.value.canon;
    App::get().run(this, [=] { return evaluate(text, dec, a, ans, 8000); }, [=, this](Value v) {
        m_busy = false;
        m_wait->stop();
        show(v, false);
        if (!v.ok()) {
            if (v.err <= Err::Args) m_entry->setCursorPosition(v.pos);
            return;
        }
        m_result->rise();
        m_committed = true;
        m_back = -1;
        // "Ans" means nothing later on: write what it was.
        static const QRegularExpression word(QStringLiteral("ans"), QRegularExpression::CaseInsensitiveOption);
        m_last = {relocalize(text, dec, u'.').replace(word, reuse(m_last)), v, a};
        m_history->add(m_last);
    });
}
