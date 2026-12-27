#include "pages.h"
#include <QtNetwork>
#include <QtWidgets>

using namespace calc;

const QVector<Mode> &modes()
{
    static const QVector<Mode> m{{"basic", "basic", "Basic"}, {"sci", "sci", "Scientific"}, {"stats", "stats", "Statistics"},
        {"bases", "bases", "Number bases"}, {"convert", "convert", "Converter"}, {"graph", "graph", "Graphs"},
        {"equations", "equation", "Equations"}, {"matrices", "matrix", "Matrices"}, {"money", "money", "Money"}, {"dates", "dates", "Dates"}};
    return m;
}

namespace {

void say(QLabel *l, const QString &t) { l->setText(t); l->setVisible(!t.isEmpty()); }
void shrink(QLayout *l, int count = 0) // deletes what is left over
{
    while (l->count() > count) { auto *i = l->takeAt(l->count() - 1); delete i->widget(); delete i; }
}
bool blank(const QStringList &t) { return std::all_of(t.begin(), t.end(), [](const QString &s) { return s.trimmed().isEmpty(); }); }
bool insertInLast(const QWidget *page, const QString &t) // where the cursor was
{
    if (!NumEdit::last || !page->isAncestorOf(NumEdit::last)) return false;
    NumEdit::last->type(t);
    NumEdit::last->setFocus();
    return true;
}

// Inputs above, results below, scrolls when it does not fit.
class FormPage : public Page
{
public:
    explicit FormPage(QWidget *parent) : Page(parent)
    {
        auto *outer = new QVBoxLayout(this);
        outer->setContentsMargins(0, 0, 0, 0);
        auto *scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setFocusPolicy(Qt::NoFocus);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        outer->addWidget(scroll);
        auto *body = new QWidget;
        box = new QVBoxLayout(body);
        box->setContentsMargins(14, 6, 14, 14);
        box->setSpacing(8);
        scroll->setWidget(body);
        scroll->viewport()->setAutoFillBackground(false);
        body->setAutoFillBackground(false);
        m_timer.setSingleShot(true);
        m_timer.setInterval(60);
        connect(&m_timer, &QTimer::timeout, this, [this] { compute(); });
        connect(&App::get(), &App::formatChanged, this, [this] { later(); });
        connect(&App::get(), &App::angleChanged, this, [this] { later(); });
    }
    void activate() override { if (first) { first->setFocus(); if (auto *e = qobject_cast<QLineEdit *>(first)) e->selectAll(); } }
    bool insertText(const QString &t) override { return insertInLast(this, t); }
protected:
    virtual void compute() = 0;
    void later() { m_timer.start(); }
    // Fixed texts follow the language.
    void text(const char *t, std::function<void(QString)> set)
    {
        set(T(t));
        connect(&App::get(), &App::languageChanged, this, [t, set] { set(T(t)); });
    }
    QLabel *label(const char *t)
    {
        auto *l = new QLabel;
        l->setWordWrap(true);
        text(t, [l](const QString &s) { l->setText(s); });
        return l;
    }
    NumEdit *field(const QString &value = {})
    {
        auto *e = new NumEdit;
        e->setText(relocalize(value, u'.', App::get().decimal()));
        e->setAlignment(Qt::AlignRight);
        connect(e, &QLineEdit::textChanged, this, [this] { later(); });
        if (!first) first = e;
        return e;
    }
    // label over or beside its editor
    QWidget *row(const char *t, QWidget *editor)
    {
        auto *w = new QWidget;
        auto *h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        QLabel *l = label(t);
        l->setBuddy(editor);
        text(t, [editor](const QString &s) { editor->setAccessibleName(s); });
        h->addWidget(l, 5);
        h->addWidget(editor, 6);
        return w;
    }
    QComboBox *choices(const QVector<const char *> &items, const char *name)
    {
        QStringList l;
        for (const char *i : items) l << T(i);
        auto *c = combo(l, T(name));
        connect(&App::get(), &App::languageChanged, c, [c, items, name] {
            for (int i = 0; i < items.size(); ++i) c->setItemText(i, T(items[i]));
            c->setAccessibleName(T(name));
        });
        connect(c, &QComboBox::currentIndexChanged, this, [this] { later(); });
        return c;
    }
    ResultRow *result(const char *t, bool strong = false)
    {
        auto *r = new ResultRow(T(t));
        r->strong = strong;
        text(t, [r](const QString &s) { r->setLabel(s); });
        return r;
    }
    void note(QLabel *l) const { QFont f = l->font(); f.setPixelSize(12); l->setFont(f); l->setForegroundRole(QPalette::PlaceholderText); }
    QVBoxLayout *box;
    QWidget *first = nullptr;
private:
    QTimer m_timer;
};

QString numberError(const QString &t, Err e) { return t.simplified().left(20) + QStringLiteral(": ") + errorText(e == Err::None ? Err::Domain : e, t.simplified().left(20)); }

// ---- statistics ----------------------------------------------------------------------

// Reads "." and "," as the number entry does.
class DataEdit : public QPlainTextEdit
{
protected:
    void keyPressEvent(QKeyEvent *e) override
    {
        if (e->text() == u"." || (e->text() == u"," && e->modifiers() & Qt::KeypadModifier)) insertPlainText(App::get().decimal());
        else QPlainTextEdit::keyPressEvent(e);
    }
    void insertFromMimeData(const QMimeData *data) override
    {
        QString t = data->text();
        if (App::get().decimal() == u',') { // each number apart: the spaces between them are not thousands
            static const QRegularExpression word(QStringLiteral("[^\\s;]+"));
            QString out;
            qsizetype from = 0;
            for (auto it = word.globalMatch(t); it.hasNext();) {
                const auto m = it.next();
                out += t.mid(from, m.capturedStart() - from) + cleanPaste(m.captured(), u',');
                from = m.capturedEnd();
            }
            t = out + t.mid(from);
        }
        insertPlainText(t);
    }
};

class StatsPage : public FormPage
{
public:
    explicit StatsPage(QWidget *parent) : FormPage(parent)
    {
        m_kind = choices({"One list of numbers", "Pairs x, y (one pair per line)"}, "Type of data");
        box->addWidget(m_kind);
        m_data = new DataEdit;
        m_data->setTabChangesFocus(true);
        m_data->setMinimumHeight(96);
        m_data->setMaximumHeight(150);
        text("Type or paste numbers, separated by spaces or lines", [this](const QString &s) { m_data->setPlaceholderText(s); m_data->setAccessibleName(s); });
        first = m_data;
        connect(m_data, &QPlainTextEdit::textChanged, this, [this] { later(); });
        connect(&App::get(), &App::formatChanged, this, [this, was = App::get().decimal()]() mutable {
            const QChar now = App::get().decimal();
            if (now != was) m_data->setPlainText(relocalize(m_data->toPlainText(), was, now));
            was = now;
        });
        box->addWidget(m_data);
        m_message = new QLabel;
        m_message->setWordWrap(true);
        box->addWidget(m_message);
        m_rows = new QVBoxLayout;
        m_rows->setSpacing(0);
        box->addLayout(m_rows);
        box->addStretch(1);
        later();
    }
    bool insertText(const QString &t) override { m_data->insertPlainText(t); m_data->setFocus(); return true; }
protected:
    struct Out { QString error; QVector<QPair<QByteArray, Value>> rows; };
    void compute() override
    {
        const QString all = m_data->toPlainText().left(400000);
        const bool pairs = m_kind->currentIndex() == 1;
        const QChar dec = App::get().decimal();
        const Angle angle = App::get().angle;
        App::get().run(this, [=] {
            Out o;
            // ';' and tabs always separate; ',' does too unless it is the decimal sign.
            static const QRegularExpression point(QStringLiteral("[\\s;,]+")), comma(QStringLiteral("[\\s;]+"));
            const QRegularExpression &sep = dec == u',' ? comma : point;
            QVector<Q> v, x, y;
            for (const QString &line : all.split(u'\n')) {
                const QStringList cells = line.split(sep, Qt::SkipEmptyParts);
                if (pairs && !cells.isEmpty() && cells.size() != 2) { o.error = T("Each line needs two numbers: %1").arg(line.simplified().left(30)); return o; }
                QVector<Q> here;
                for (QString c : cells) {
                    // Plain numbers are read directly; the engine is for 1/3 or √2.
                    static const QRegularExpression simple(QStringLiteral("^[-−+]?\\d{1,40}(\\.\\d{1,40})?$"));
                    QString s = c;
                    s.replace(dec, u'.').replace(u'−', u'-');
                    if (simple.match(s).hasMatch()) {
                        const bool neg = s.startsWith(u'-');
                        if (neg || s.startsWith(u'+')) s.remove(0, 1);
                        const qsizetype dot = s.indexOf(u'.');
                        QString den = QStringLiteral("1");
                        if (dot >= 0) { den += QString(s.size() - dot - 1, u'0'); s.remove(dot, 1); }
                        Q q(mpz_class(s.toStdString(), 10), mpz_class(den.toStdString(), 10));
                        q.canonicalize();
                        here.push_back(neg ? Q(-q) : q);
                        continue;
                    }
                    const Number1 n = readNumber(c, dec, angle);
                    if (!n.q) { o.error = numberError(c, n.err); return o; }
                    here.push_back(*n.q);
                }
                if (pairs) { if (here.size() == 2) { x.push_back(here[0]); y.push_back(here[1]); } }
                else v += here;
            }
            if (!pairs) {
                for (const Stat &s : describe(v)) o.rows.push_back({s.name, s.value});
                return o;
            }
            if (x.isEmpty()) return o;
            const Regression r = regress(x, y);
            if (!r.ok) { o.error = T("At least two different x values are needed"); return o; }
            o.rows = {{"Count", fromQ(Q(long(x.size())))}, {"Slope", r.slope}, {"Intercept", r.intercept}, {"Correlation r", r.r}, {"r squared", r.r2}};
            const auto sx = describe(x), sy = describe(y);
            o.rows.push_back({"Mean of x", sx[2].value});
            o.rows.push_back({"Mean of y", sy[2].value});
            return o;
        }, [=](Out o) {
            say(m_message, o.error);
            shrink(m_rows, int(o.rows.size()));
            while (m_rows->count() < o.rows.size()) m_rows->addWidget(new ResultRow({}));
            for (int i = 0; i < o.rows.size(); ++i) {
                auto *r = static_cast<ResultRow *>(m_rows->itemAt(i)->widget());
                r->setLabel(T(o.rows[i].first));
                r->setValue(o.rows[i].second);
            }
        });
    }
private:
    QComboBox *m_kind;
    QPlainTextEdit *m_data;
    QLabel *m_message;
    QVBoxLayout *m_rows;
};

// ---- number bases ------------------------------------------------------------------------

class BitGrid : public QWidget
{
public:
    std::function<void(quint64)> changed;
    quint64 value = 0;
    int bits = 32;
    BitGrid() { setFocusPolicy(Qt::TabFocus); setMouseTracking(true); setCursor(Qt::PointingHandCursor); }
    QSize sizeHint() const override { return {300, bits <= 16 ? 24 : bits == 32 ? 46 : 90}; }
    void set(quint64 v, int b)
    {
        value = v;
        if (b != bits) { bits = b; m_at = std::min(m_at, b - 1); updateGeometry(); }
        setAccessibleName(T("Bits") + u' ' + QString::number(v, 2));
        update();
    }
protected:
    int cols() const { return std::min(bits, 16); }
    QRectF cell(int bit) const
    {
        const int i = bits - 1 - bit, c = i % cols(), rows = std::max(1, bits / 16);
        const qreal w = (width() - 12) / 16.0, h = qreal(height()) / rows;
        const int col = c + 16 - cols();
        return {col * w + (col / 4) * 4, (i / cols()) * h, w, h};
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const Look &l = look();
        QFont f = font();
        f.setPixelSize(13);
        for (int b = 0; b < bits; ++b) {
            const bool on = value >> b & 1;
            const QRectF r = cell(b);
            f.setWeight(on ? QFont::Bold : QFont::Normal);
            p.setFont(f);
            p.setPen(on ? l.text : l.dim);
            p.drawText(r, Qt::AlignCenter, on ? "1" : "0");
            if (hasFocus() && b == m_at) { p.setPen(QPen(l.text, 1.5)); p.drawRoundedRect(r.adjusted(1, 1, -1, -1), 3, 3); }
        }
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        for (int b = 0; b < bits; ++b)
            if (cell(b).contains(e->pos())) { m_at = b; if (changed) changed(value ^ (quint64(1) << b)); }
    }
    void keyPressEvent(QKeyEvent *e) override
    {
        if (e->key() == Qt::Key_Left) m_at = std::min(bits - 1, m_at + 1);
        else if (e->key() == Qt::Key_Right) m_at = std::max(0, m_at - 1);
        else if (e->key() == Qt::Key_Space) { if (changed) changed(value ^ (quint64(1) << m_at)); }
        else { QWidget::keyPressEvent(e); return; }
        update();
    }
private:
    int m_at = 0;
};

class BasesPage : public Page
{
public:
    explicit BasesPage(QWidget *parent) : Page(parent)
    {
        QSettings *s = App::get().settings;
        auto *box = new QVBoxLayout(this);
        box->setContentsMargins(10, 4, 10, 10);
        box->setSpacing(6);
        m_entry = new NumEdit;
        m_entry->raw = true;
        m_entry->setAlignment(Qt::AlignRight);
        m_entry->setStyleSheet("font-size:20px");
        box->addWidget(m_entry);
        m_message = new QLabel;
        m_message->setAlignment(Qt::AlignRight);
        m_message->setMinimumHeight(18);
        box->addWidget(m_message);
        auto *group = new QButtonGroup(this);
        static const char *const names[] = {"HEX", "DEC", "OCT", "BIN"};
        auto *grid = new QGridLayout;
        grid->setSpacing(2);
        for (int i = 0; i < 4; ++i) {
            auto *b = new QToolButton;
            b->setText(names[i]);
            b->setCheckable(true);
            b->setFixedWidth(56);
            group->addButton(b, i);
            m_rows[i] = new ResultRow({});
            grid->addWidget(b, i, 0);
            grid->addWidget(m_rows[i], i, 1);
        }
        box->addLayout(grid);
        m_bits = new BitGrid;
        m_bits->changed = [this](quint64 v) { m_entry->setText(bitsText(v, m_base, width_(), sign())); };
        box->addWidget(m_bits);
        auto *opts = new QHBoxLayout;
        m_width = combo({"8 bit", "16 bit", "32 bit", "64 bit"}, T("Size"));
        m_width->setCurrentIndex(std::clamp(s->value("bits", 3).toInt(), 0, 3));
        m_signed = combo({T("Signed"), T("Unsigned")}, T("Sign"));
        m_signed->setCurrentIndex(s->value("unsigned", 0).toInt() ? 1 : 0);
        opts->addWidget(m_width);
        opts->addWidget(m_signed);
        box->addLayout(opts);

        auto *keys = new QGridLayout;
        keys->setSpacing(2);
        const QStringList k{"AND", "OR", "XOR", "NOT", "C", "⌫", "<<", ">>", "mod", "(", ")", "÷", "A", "B", "7", "8", "9", "×",
                            "C ", "D", "4", "5", "6", "−", "E", "F", "1", "2", "3", "+"};
        for (int i = 0; i < k.size(); ++i) addKey(keys, k[i], i / 6, i % 6, 1);
        addKey(keys, "0", 5, 0, 3);
        addKey(keys, "=", 5, 3, 3);
        box->addLayout(keys, 1);

        connect(group, &QButtonGroup::idClicked, this, [this](int i) { setBase(i); });
        connect(m_entry, &QLineEdit::textChanged, this, [this] { compute(); });
        connect(m_entry, &QLineEdit::returnPressed, this, [this] { accept(); });
        auto size = [this, s] {
            // The same number in the new size, as a cast would give.
            const quint64 v = m_value;
            const bool had = m_ok;
            s->setValue("bits", m_width->currentIndex());
            s->setValue("unsigned", m_signed->currentIndex());
            if (had) m_entry->setText(bitsText(v, m_base, width_(), sign()));
            compute();
        };
        connect(m_width, &QComboBox::currentIndexChanged, this, size);
        connect(m_signed, &QComboBox::currentIndexChanged, this, size);
        connect(&App::get(), &App::languageChanged, this, [this] {
            m_signed->setItemText(0, T("Signed"));
            m_signed->setItemText(1, T("Unsigned"));
            compute();
        });
        const int b = std::clamp(s->value("base", 1).toInt(), 0, 3);
        group->button(b)->setChecked(true);
        setBase(b);
    }
    void activate() override { m_entry->setFocus(); }
private:
    int width_() const { return 8 << m_width->currentIndex(); }
    bool sign() const { return m_signed->currentIndex() == 0; }
    void addKey(QGridLayout *g, const QString &t, int r, int c, int span)
    {
        const bool digit = (t.size() == 1 && ((t[0] >= u'0' && t[0] <= u'9') || (t[0] >= u'A' && t[0] <= u'F' && t != u"C"))) || t == u"C ";
        const auto role = t == u"=" ? Key::Equals : t == u"C" ? Key::Clear : digit ? Key::Digit : r < 1 ? Key::Function : Key::Operator;
        auto *k = new Key(t == u"C " ? QStringLiteral("C") : t == u"C" ? QStringLiteral("CLR") : t, role);
        k->scale = t.size() > 1 && !digit ? 0.8 : 1;
        if (t == u"C") k->setAccessibleName(T("Clear"));
        if (t == u"⌫") k->setAccessibleName(T("Delete the last character"));
        if (digit) m_digits.push_back(k);
        connect(k, &QAbstractButton::clicked, this, [this, k, t, digit] {
            if (t == u"=") accept();
            else if (t == u"C") m_entry->clear();
            else if (t == u"⌫") m_entry->backspace();
            else if (digit || t == u"(" || t == u")") m_entry->type(k->text());
            else m_entry->type(u' ' + t + u' ');
            if (!k->hasFocus()) m_entry->setFocus();
        });
        g->addWidget(k, r, c, 1, span);
    }
    void setBase(int i)
    {
        static const int bases[] = {16, 10, 8, 2};
        const bool had = m_ok;
        const quint64 v = m_value;
        m_base = bases[i];
        App::get().settings->setValue("base", i);
        for (Key *k : std::as_const(m_digits)) k->setEnabled(k->text().toInt(nullptr, 16) < m_base);
        if (had) m_entry->setText(bitsText(v, m_base, width_(), sign()));
        compute();
        m_entry->setFocus();
    }
    void accept() { if (m_ok) m_entry->setText(bitsText(m_value, m_base, width_(), sign())); else m_message->setText(errorText(m_err)); }
    void compute()
    {
        const Bits b = bitsEval(m_entry->text(), m_base, width_(), sign());
        m_ok = b.err == Err::None;
        m_err = b.err;
        if (m_ok) m_value = b.value;
        // "1 +" is not a mistake yet; a number that does not fit is.
        m_message->setText(b.err == Err::DivZero ? errorText(b.err) : b.err == Err::TooBig ? T("It does not fit in %1 bits").arg(width_()) : QString());
        static const int bases[] = {16, 10, 8, 2};
        for (int i = 0; i < 4; ++i) {
            const QString plain = m_ok ? bitsText(m_value, bases[i], width_(), sign()) : QString();
            const QString t = bases[i] == 10 ? groupDigits(plain, App::get().format.group) : groupDigits(plain, QStringLiteral(" "), bases[i] == 8 ? 3 : 4);
            m_rows[i]->set(t, plain);
        }
        m_bits->set(m_ok ? m_value : 0, width_());
    }
    NumEdit *m_entry;
    QLabel *m_message;
    ResultRow *m_rows[4];
    BitGrid *m_bits;
    QComboBox *m_width, *m_signed;
    QVector<Key *> m_digits;
    int m_base = 10;
    quint64 m_value = 0;
    bool m_ok = false;
    Err m_err = Err::Empty;
};

// ---- converter ------------------------------------------------------------------------------

struct Rates {
    QHash<QString, QString> perDollar; // as written by the service, never through a double
    QDateTime when;
    static QString path() { return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/rates.json"); }
    bool read(const QByteArray &json)
    {
        const QJsonObject o = QJsonDocument::fromJson(json).object();
        const qint64 t = qint64(o["time_last_update_unix"].toDouble());
        if (o["result"].toString() != u"success" || o["base_code"].toString() != u"USD" || t <= 0) return false;
        QHash<QString, QString> r;
        const QJsonObject rates = o["rates"].toObject();
        for (auto it = rates.begin(); it != rates.end(); ++it) {
            const double v = it.value().toDouble();
            if (it.key().size() == 3 && v > 0 && std::isfinite(v)) r.insert(it.key(), QString::number(v, 'g', 15).replace(u'e', u'E'));
        }
        if (r.size() < 50) return false;
        perDollar = r;
        when = QDateTime::fromSecsSinceEpoch(t);
        return true;
    }
};

const QHash<QString, QStringList> &currencyNames()
{
    static const QHash<QString, QStringList> n = [] {
        QHash<QString, QStringList> h;
        QFile f(QStringLiteral(":/currencies.tsv"));
        if (f.open(QIODevice::ReadOnly))
            for (const QString &l : QString::fromUtf8(f.readAll()).split(u'\n'))
                if (const QStringList c = l.split(u'\t'); c.size() == 7) h.insert(c[0], c.mid(1));
        return h;
    }();
    return n;
}

class ConvertPage : public FormPage
{
public:
    explicit ConvertPage(QWidget *parent) : FormPage(parent)
    {
        for (const Unit &u : units()) if (!m_categories.contains(u.category)) m_categories << u.category;
        m_categories.insert(5, QStringLiteral("Currency"));
        m_category = combo({}, T("Type of unit"));
        m_category->setIconSize({0, 0});
        box->addWidget(m_category);
        m_from = field(QStringLiteral("1"));
        m_from->setStyleSheet("font-size:20px");
        m_a = combo({}, T("From"));
        m_b = combo({}, T("To"));
        box->addWidget(m_from);
        box->addWidget(m_a);
        auto *swap = new QToolButton;
        swap->setObjectName("swap");
        auto skin = [swap] { swap->setIcon(icon("swap", look().text)); };
        skin();
        connect(&App::get(), &App::lookChanged, swap, skin);
        text("Swap units", [swap](const QString &s) { swap->setToolTip(s); swap->setAccessibleName(s); });
        connect(swap, &QToolButton::clicked, this, [this] { const int a = m_a->currentIndex(); m_a->setCurrentIndex(m_b->currentIndex()); m_b->setCurrentIndex(a); });
        box->addWidget(swap, 0, Qt::AlignHCenter);
        m_to = new ResultLabel;
        m_to->plainStyle = true;
        m_to->big = 30;
        box->addWidget(m_to);
        box->addWidget(m_b);
        m_note = new QLabel;
        m_note->setWordWrap(true);
        connect(m_note, &QLabel::linkActivated, this, [this](const QString &l) { if (l == u"retry") refresh(); else QDesktopServices::openUrl(l); });
        note(m_note);
        box->addWidget(m_note);
        m_all = new QVBoxLayout;
        m_all->setSpacing(0);
        box->addLayout(m_all);
        box->addStretch(1);

        QFile f(Rates::path());
        if (f.open(QIODevice::ReadOnly)) m_rates.read(f.readAll());
        fillCategories();
        QSettings *s = App::get().settings;
        const int c = std::max(0, int(m_categories.indexOf(s->value("category", "Length").toString())));
        m_category->setCurrentIndex(c);
        fillUnits();
        connect(m_category, &QComboBox::currentIndexChanged, this, [this] { App::get().settings->setValue("category", cat()); fillUnits(); });
        for (QComboBox *b : {m_a, m_b})
            connect(b, &QComboBox::currentIndexChanged, this, [this] {
                if (m_filling) return;
                App::get().settings->setValue("units/" + cat(), QStringList{m_a->currentData().toString(), m_b->currentData().toString()});
                later();
            });
        connect(&App::get(), &App::languageChanged, this, [this] { fillCategories(); fillUnits(); });
    }
    void activate() override { FormPage::activate(); if (cat() == u"Currency") refresh(); }
protected:
    QString cat() const { return m_categories.value(m_category->currentIndex()); }
    void fillCategories()
    {
        QSignalBlocker b(m_category);
        const int at = m_category->currentIndex();
        m_category->clear();
        for (const QString &c : std::as_const(m_categories)) m_category->addItem(T(c.toLatin1()));
        m_category->setCurrentIndex(std::max(0, at));
    }
    void fillUnits()
    {
        m_filling = true;
        QStringList saved = App::get().settings->value("units/" + cat()).toStringList();
        m_a->clear();
        m_b->clear();
        if (cat() == u"Currency") {
            QStringList codes = m_rates.perDollar.keys();
            std::sort(codes.begin(), codes.end(), [](const QString &a, const QString &b) {
                const bool x = currencyNames().contains(a), y = currencyNames().contains(b);
                return x != y ? x : a < b;
            });
            for (const QString &c : std::as_const(codes)) {
                const QString name = currencyNames().value(c).value(languageIndex());
                for (QComboBox *b : {m_a, m_b}) b->addItem(name.isEmpty() ? c : c + QStringLiteral(" · ") + name, c);
            }
            if (saved.size() != 2) {
                QString mine = QLocale::system().currencySymbol(QLocale::CurrencyIsoCode);
                saved = {QStringLiteral("USD"), mine == u"USD" || !codes.contains(mine) ? QStringLiteral("EUR") : mine};
            }
            refresh();
        } else {
            for (const Unit &u : units())
                if (u.category == cat())
                    for (QComboBox *b : {m_a, m_b}) b->addItem(u.names[languageIndex()] + QStringLiteral(" (") + u.symbol + u')', u.symbol);
        }
        if (saved.size() != 2) saved = {m_a->itemData(0).toString(), m_b->itemData(1).toString()};
        m_a->setCurrentIndex(std::max(0, m_a->findData(saved[0])));
        m_b->setCurrentIndex(std::max(0, m_b->findData(saved[1])));
        m_filling = false;
        shrink(m_all);
        if (cat() != u"Currency")
            for (int i = 0; i < m_a->count(); ++i) m_all->addWidget(new ResultRow(m_a->itemText(i)));
        later();
    }
    void refresh()
    {
        if (m_loading || (m_rates.when.isValid() && m_rates.when.secsTo(QDateTime::currentDateTime()) < 24 * 3600 + 600)) return;
        m_loading = true;
        m_failed = false;
        if (!m_net) m_net = new QNetworkAccessManager(this);
        QNetworkRequest r(QUrl(QStringLiteral("https://open.er-api.com/v6/latest/USD")));
        r.setTransferTimeout(15000);
        r.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Kalky"));
        QNetworkReply *reply = m_net->get(r);
        connect(reply, &QNetworkReply::finished, this, [this, reply] {
            reply->deleteLater();
            m_loading = false;
            const QByteArray data = reply->error() == QNetworkReply::NoError ? reply->read(1 << 20) : QByteArray();
            const bool had = !m_rates.perDollar.isEmpty();
            m_failed = !m_rates.read(data);
            if (!m_failed) {
                QSaveFile f(Rates::path());
                if (f.open(QIODevice::WriteOnly)) { f.write(data); f.commit(); }
                if (!had && cat() == u"Currency") { fillUnits(); return; }
            }
            later();
        });
        later();
    }
    void compute() override
    {
        const bool money = cat() == u"Currency";
        m_note->setVisible(money || cat() == u"Data");
        if (cat() == u"Data") m_note->setText(T("1 kB is 1000 bytes; 1 KiB is 1024 bytes."));
        if (money) {
            QString n;
            if (m_loading) n = T("Getting today's rates…") + u' ';
            else if (m_failed) n = T("The rates could not be updated.") + QStringLiteral(" <a href=\"retry\">") + T("Try again") + QStringLiteral("</a>. ");
            if (m_rates.when.isValid()) n += T("Rates of %1.").arg(QLocale(resolvedLanguage()).toString(m_rates.when.date(), QLocale::LongFormat)) + u' ';
            m_note->setText(n + QStringLiteral("<a href=\"https://www.exchangerate-api.com\">Rates By Exchange Rate API</a>"));
        }
        const QString text = m_from->text(), from = m_a->currentData().toString(), to = m_b->currentData().toString();
        const QChar dec = App::get().decimal();
        const Angle angle = App::get().angle;
        if (text.trimmed().isEmpty() || from.isEmpty() || to.isEmpty()) {
            App::get().cancel(this);
            m_to->set({}, {}, true);
            for (int i = 0; i < m_all->count(); ++i) static_cast<ResultRow *>(m_all->itemAt(i)->widget())->set({});
            return;
        }
        if (money) {
            const QString fa = m_rates.perDollar.value(from), fb = m_rates.perDollar.value(to);
            App::get().run(this, [=] {
                Value v = evaluate(text, dec, angle);
                return v.ok() ? evaluateCanon(QStringLiteral("(%1*(%2)/(%3))").arg(v.canon, fb, fa)) : v;
            }, [=](Value v) {
                Format f = App::get().format; // rates have about six certain digits
                if (from != to) f.digits = std::min(f.digits, 7);
                m_to->setValue(v, f);
            });
            return;
        }
        QVector<Unit> list;
        for (const Unit &u : units()) if (u.category == cat()) list.push_back(u);
        const int a = m_a->currentIndex(), b = m_b->currentIndex();
        App::get().run(this, [=] {
            QVector<Value> out;
            const Value v = evaluate(text, dec, angle);
            for (const Unit &u : list) out.push_back(v.ok() ? convert(v.canon, list[a], u) : v);
            return out;
        }, [=](QVector<Value> out) {
            if (out.size() != m_all->count() || b < 0 || b >= out.size()) return;
            m_to->setValue(out[b], App::get().format);
            for (int i = 0; i < out.size(); ++i) {
                auto *r = static_cast<ResultRow *>(m_all->itemAt(i)->widget());
                if (out[i].ok()) r->setValue(out[i]); else r->set({});
            }
        });
    }
private:
    QStringList m_categories;
    QComboBox *m_category, *m_a, *m_b;
    NumEdit *m_from;
    ResultLabel *m_to;
    QLabel *m_note;
    QVBoxLayout *m_all;
    Rates m_rates;
    QNetworkAccessManager *m_net = nullptr;
    bool m_loading = false, m_failed = false, m_filling = false;
};

// ---- graphs ------------------------------------------------------------------------------------

QColor curve(int i, const QColor &background)
{
    static const QColor light[] = {0x1F6F5C, 0xB23A48, 0x3056A8, 0x8A5A00}, night[] = {0x6CC3AB, 0xFF9A9A, 0x8FB4FF, 0xF0C060};
    return background.lightness() < 128 ? night[i] : light[i];
}

// A curve, from left to right, as few straight pieces as look the same. Qt goes
// through every crossing of a pixel row to fill a stroke, so what costs is each
// piece, how far it goes outside and how wide the whole stroke is.
class Trace
{
public:
    explicit Trace(double height) : m_top(-Margin), m_bottom(height + Margin) {}
    void to(QPointF p)
    {
        if (!m_on) { m_on = true; start(m_last = p); return; }
        const double slope = (p.y() - m_from.y()) / (p.x() - m_from.x());
        if (slope < m_low || slope > m_high) { flush(); start(m_last); } // it would leave some point too far
        const double run = p.x() - m_from.x(), s = (p.y() - m_from.y()) / run, off = Close * std::hypot(1, s) / run;
        m_low = std::max(m_low, s - off);
        m_high = std::min(m_high, s + off);
        m_last = p;
    }
    void lift() { if (m_on) flush(); m_on = m_joined = false; }
    // In narrow strips, each with only its part of the curve: the same pixels, sooner.
    void paint(QPainter &p, const QRect &area) const
    {
        const auto left = [](const QPointF &q, double x) { return q.x() < x; };
        for (int x = area.left(); x <= area.right(); x += Strip) {
            QPainterPath path;
            for (const QPolygonF &l : m_lines) {
                auto a = std::lower_bound(l.begin(), l.end(), x - 4.0, left), b = std::lower_bound(a, l.end(), x + Strip + 4.0, left);
                if (a != l.begin()) --a;
                if (b != l.end()) ++b;
                if (b - a < 2) continue;
                path.moveTo(*a);
                while (++a != b) path.lineTo(*a);
            }
            if (path.isEmpty()) continue;
            p.save();
            p.setClipRect(QRect(x, area.top(), Strip, area.height()), Qt::IntersectClip);
            p.drawPath(path);
            p.restore();
        }
    }
private:
    void start(QPointF p) { m_from = p; m_low = -INFINITY; m_high = INFINITY; }
    void flush() // the piece from m_from to m_last, cut exactly where it leaves the picture
    {
        QPointF a = m_from, b = m_last;
        if (a == b) return;
        if (std::min(a.y(), b.y()) > m_bottom || std::max(a.y(), b.y()) < m_top) { m_joined = false; return; }
        const auto at = [&](double y) { return QPointF(m_from.x() + (m_last.x() - m_from.x()) * (y - m_from.y()) / (m_last.y() - m_from.y()), y); };
        const bool cutA = a.y() < m_top || a.y() > m_bottom, cutB = b.y() < m_top || b.y() > m_bottom;
        if (cutA) a = at(a.y() < m_top ? m_top : m_bottom);
        if (cutB) b = at(b.y() < m_top ? m_top : m_bottom);
        if (!m_joined || cutA) m_lines << QPolygonF{a};
        m_lines.last() << b;
        m_joined = !cutB;
    }
    enum { Margin = 8, Strip = 128 };
    static constexpr double Close = 0.04; // of a pixel
    double m_top, m_bottom, m_low = 0, m_high = 0;
    QPointF m_from, m_last;
    QVector<QPolygonF> m_lines;
    bool m_on = false, m_joined = false;
};

class Plot : public QWidget
{
public:
    QVector<std::shared_ptr<Node>> f{nullptr, nullptr, nullptr, nullptr};
    Plot()
    {
        setMouseTracking(true);
        setFocusPolicy(Qt::StrongFocus);
        setMinimumHeight(180);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setCursor(Qt::CrossCursor);
    }
    void home() { m_center = {}; m_scale = 0; redraw(); }
    void redraw() { m_picture = {}; update(); } // the curves, not just what follows the pointer
    void zoom(double k, QPointF at)
    {
        const QPointF w = toWorld(at);
        const double s = scale() * k;
        if (s < 1e-9 || s > 1e9) return;
        m_scale = s;
        const QPointF now = toWorld(at);
        m_center += w - now;
        redraw();
    }
protected:
    double scale() const { return m_scale > 0 ? m_scale : 20.0 / std::max(1, std::min(width(), height())); } // units per pixel
    QPointF toWorld(QPointF p) const { return {m_center.x() + (p.x() - width() / 2.0) * scale(), m_center.y() - (p.y() - height() / 2.0) * scale()}; }
    QPointF toPixel(QPointF w) const { return {width() / 2.0 + (w.x() - m_center.x()) / scale(), height() / 2.0 - (w.y() - m_center.y()) / scale()}; }
    static QString num(double v)
    {
        QString s = QString::number(v, 'g', 7);
        return s.replace(u'.', App::get().decimal()).replace(u'-', u'−');
    }
    void drawCurves(QPainter &p)
    {
        p.setRenderHint(QPainter::Antialiasing);
        const Look &l = look();
        QPainterPath clip;
        clip.addRoundedRect(QRectF(rect()), 8, 8);
        p.setClipPath(clip);
        p.fillRect(rect(), l.display);
        const double s = scale();
        // A step of 1, 2 or 5 that leaves some 80 pixels between lines.
        const double raw = 80 * s, mag = std::pow(10, std::floor(std::log10(raw)));
        const double step = raw / mag < 1.5 ? mag : raw / mag < 3.5 ? 2 * mag : raw / mag < 7.5 ? 5 * mag : 10 * mag;
        const QPointF a = toWorld({0, qreal(height())}), b = toWorld({qreal(width()), 0});
        QColor faint = l.onDisplay, axis = l.onDisplay;
        faint.setAlpha(34);
        axis.setAlpha(150);
        QFont small = font();
        small.setPixelSize(11);
        p.setFont(small);
        const QPointF zero = toPixel({0, 0});
        const double tx = std::clamp(zero.y() + 13, 13.0, height() - 5.0), ty = std::clamp(zero.x() + 5, 5.0, width() - 40.0);
        for (long long i = (long long)std::ceil(a.x() / step); i * step <= b.x(); ++i) {
            const double x = toPixel({i * step, 0}).x();
            p.setPen(QPen(i ? faint : axis, 1));
            p.drawLine(QPointF(x, 0), QPointF(x, height()));
            if (i) { p.setPen(l.dimDisplay); p.drawText(QPointF(x + 3, tx), num(i * step)); }
        }
        for (long long i = (long long)std::ceil(a.y() / step); i * step <= b.y(); ++i) {
            const double y = toPixel({0, i * step}).y();
            p.setPen(QPen(i ? faint : axis, 1));
            p.drawLine(QPointF(0, y), QPointF(width(), y));
            if (i) { p.setPen(l.dimDisplay); p.drawText(QPointF(ty, y - 3), num(i * step)); }
        }
        for (int k = 0; k < f.size(); ++k) {
            if (!f[k]) continue;
            Trace trace(height());
            bool pen = false;
            double last = NAN, lastX = 0;
            const int n = width() * 2;
            for (int i = 0; i <= n; ++i) {
                const double x = m_center.x() + (i / 2.0 - width() / 2.0) * s, y = quick(*f[k], x, Angle::Rad);
                if (!std::isfinite(y)) { trace.lift(); pen = false; last = NAN; continue; }
                // An asymptote or a step is not joined: the middle is nowhere near either end.
                if (pen && std::fabs(y - last) > height() * s * 0.25) {
                    const double m = quick(*f[k], (x + lastX) / 2, Angle::Rad), lo = std::min(y, last), hi = std::max(y, last);
                    const double q = (hi - lo) * 0.02;
                    if (!std::isfinite(m) || m < lo + q || m > hi - q) pen = false;
                }
                if (!pen) trace.lift();
                trace.to({i / 2.0, std::clamp(height() / 2.0 - (y - m_center.y()) / s, -1e4, 1e4)});
                pen = true;
                last = y;
                lastX = x;
            }
            p.setPen(QPen(curve(k, l.display), 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.setBrush(Qt::NoBrush);
            trace.lift();
            trace.paint(p, rect());
        }
    }
    void paintEvent(QPaintEvent *) override
    {
        const qreal ratio = devicePixelRatioF();
        if (const QSize size = (QSizeF(this->size()) * ratio).toSize(); m_picture.size() != size) {
            m_picture = QPixmap(size);
            m_picture.setDevicePixelRatio(ratio);
            m_picture.fill(Qt::transparent);
            QPainter q(&m_picture);
            q.setFont(font());
            drawCurves(q);
        }
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.drawPixmap(0, 0, m_picture);
        const Look &l = look();
        QColor faint = l.onDisplay;
        faint.setAlpha(34);
        QFont small = font();
        if (m_mouse.x() >= 0 && !m_drag) {
            const double x = toWorld(m_mouse).x();
            int row = 0;
            small.setPixelSize(12);
            p.setFont(small);
            QStringList lines{QStringLiteral("x = ") + num(x)};
            QVector<QColor> colors{l.onDisplay};
            for (int k = 0; k < f.size(); ++k) {
                if (!f[k]) continue;
                const double y = quick(*f[k], x, Angle::Rad);
                if (!std::isfinite(y)) continue;
                lines << QStringLiteral("y = ") + num(y);
                colors << curve(k, l.display);
                p.setPen(QPen(l.display, 2));
                p.setBrush(curve(k, l.display));
                p.drawEllipse(toPixel({x, y}), 5, 5);
            }
            int w = 0;
            for (const QString &t : std::as_const(lines)) w = std::max(w, p.fontMetrics().horizontalAdvance(t));
            QRectF box(8, 8, w + 16, lines.size() * 17 + 8);
            QColor bg = l.display;
            bg.setAlpha(235);
            p.setPen(QPen(faint, 1));
            p.setBrush(bg);
            p.drawRoundedRect(box, 5, 5);
            for (const QString &t : std::as_const(lines)) { p.setPen(colors[row]); p.drawText(QPointF(16, 24 + row * 17), t); ++row; }
        }
        if (hasFocus()) { p.setPen(QPen(l.dimDisplay, 2)); p.setBrush(Qt::NoBrush); p.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 8, 8); }
    }
    void wheelEvent(QWheelEvent *e) override { zoom(std::pow(0.999, e->angleDelta().y()), e->position()); e->accept(); }
    void mousePressEvent(QMouseEvent *e) override { if (e->button() == Qt::LeftButton) { m_drag = true; m_from = e->position(); } }
    void mouseReleaseEvent(QMouseEvent *) override { m_drag = false; update(); }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (m_drag) { const QPointF d = e->position() - m_from; m_center += QPointF(-d.x(), d.y()) * scale(); m_from = e->position(); redraw(); }
        m_mouse = e->position();
        update();
    }
    void leaveEvent(QEvent *) override { m_mouse = {-1, -1}; update(); }
    void keyPressEvent(QKeyEvent *e) override
    {
        const double d = 40 * scale();
        const QPointF mid(width() / 2.0, height() / 2.0);
        switch (e->key()) {
        case Qt::Key_Left: m_center.rx() -= d; break;
        case Qt::Key_Right: m_center.rx() += d; break;
        case Qt::Key_Up: m_center.ry() += d; break;
        case Qt::Key_Down: m_center.ry() -= d; break;
        case Qt::Key_Plus: zoom(0.8, mid); break;
        case Qt::Key_Minus: zoom(1.25, mid); break;
        case Qt::Key_Home: case Qt::Key_0: home(); break;
        default: QWidget::keyPressEvent(e); return;
        }
        redraw();
    }
private:
    QPointF m_center, m_mouse{-1, -1}, m_from;
    double m_scale = 0;
    QPixmap m_picture;
    bool m_drag = false;
};

class GraphPage : public Page
{
public:
    explicit GraphPage(QWidget *parent) : Page(parent)
    {
        auto *box = new QVBoxLayout(this);
        box->setContentsMargins(10, 4, 10, 10);
        box->setSpacing(4);
        const QStringList saved = App::get().settings->value("graphs", QStringList{"sin(x)"}).toStringList();
        for (int i = 0; i < 4; ++i) {
            m_rows[i] = new QWidget;
            auto *h = new QHBoxLayout(m_rows[i]);
            h->setContentsMargins(0, 0, 0, 0);
            m_names[i] = new QLabel(QStringLiteral("y ="));
            m_edits[i] = new NumEdit;
            m_edits[i]->setText(relocalize(saved.value(i), u'.', App::get().decimal()));
            h->addWidget(m_names[i]);
            h->addWidget(m_edits[i], 1);
            box->addWidget(m_rows[i]);
            m_rows[i]->setVisible(i == 0 || !saved.value(i).isEmpty());
            connect(m_edits[i], &QLineEdit::textChanged, this, [this] { parseAll(); m_save.start(); });
        }
        m_save.setSingleShot(true);
        m_save.setInterval(1000);
        connect(&m_save, &QTimer::timeout, this, [this] { save(); });
        m_message = new QLabel;
        m_message->setWordWrap(true);
        m_plot = new Plot;
        box->addWidget(m_message);
        box->addWidget(m_plot, 1);
        auto *bar = new QHBoxLayout;
        m_add = new QPushButton;
        connect(m_add, &QPushButton::clicked, this, [this] {
            for (int i = 0; i < 4; ++i) if (m_rows[i]->isHidden()) { m_rows[i]->show(); m_edits[i]->setFocus(); break; }
            m_add->setEnabled(m_rows[3]->isHidden() || m_rows[2]->isHidden() || m_rows[1]->isHidden());
        });
        bar->addWidget(m_add);
        bar->addStretch(1);
        const QVector<QPair<QString, const char *>> tools{{"minus", "Zoom out"}, {"plus", "Zoom in"}, {"home", "Back to the centre"}};
        for (int i = 0; i < 3; ++i) {
            auto *b = new QToolButton;
            connect(b, &QToolButton::clicked, this, [this, i] {
                const QPointF mid(m_plot->width() / 2.0, m_plot->height() / 2.0);
                if (i == 2) m_plot->home(); else m_plot->zoom(i ? 0.7 : 1 / 0.7, mid);
            });
            auto skin = [b, t = tools[i]] { b->setIcon(icon(t.first, look().text)); b->setToolTip(T(t.second)); b->setAccessibleName(T(t.second)); };
            skin();
            connect(&App::get(), &App::lookChanged, b, skin);
            connect(&App::get(), &App::languageChanged, b, skin);
            bar->addWidget(b);
        }
        box->addLayout(bar);
        auto colours = [this] {
            for (int i = 0; i < 4; ++i) m_names[i]->setStyleSheet(QStringLiteral("font-weight:600;color:") + curve(i, look().window).name());
            m_plot->redraw();
        };
        colours();
        connect(&App::get(), &App::lookChanged, this, colours);
        connect(&App::get(), &App::languageChanged, this, [this] { retext(); });
        connect(&App::get(), &App::formatChanged, this, [this] { parseAll(); });
        retext();
        parseAll();
    }
    void activate() override { m_edits[0]->setFocus(); }
    bool insertText(const QString &t) override { return insertInLast(this, t); }
protected:
    void hideEvent(QHideEvent *) override { if (m_save.isActive()) save(); }
private:
    void save()
    {
        m_save.stop();
        QStringList l;
        for (NumEdit *e : m_edits) l << relocalize(e->text(), App::get().decimal(), u'.');
        App::get().settings->setValue("graphs", l);
    }
    void retext()
    {
        m_add->setText(T("Add a function"));
        for (int i = 0; i < 4; ++i) m_edits[i]->setAccessibleName(T("Function of x") + u' ' + QString::number(i + 1));
        m_edits[0]->setPlaceholderText(T("For example: x²−3x"));
        m_plot->setAccessibleName(T("Graph"));
        m_plot->setToolTip(T("Drag to move, wheel to zoom. Angles in radians."));
    }
    void parseAll()
    {
        QString problem;
        for (int i = 0; i < 4; ++i) {
            const QString t = m_edits[i]->text();
            Parsed p = parse(t, App::get().decimal(), true);
            if (!p && p.err != Err::Empty && problem.isEmpty()) problem = errorText(p.err, p.what);
            m_plot->f[i] = std::shared_ptr<Node>(std::move(p.root));
        }
        say(m_message, problem);
        m_plot->redraw();
    }
    QWidget *m_rows[4];
    QLabel *m_names[4];
    NumEdit *m_edits[4];
    QLabel *m_message;
    Plot *m_plot;
    QPushButton *m_add;
    QTimer m_save;
};

// ---- grids of cells: matrices and linear systems ---------------------------------------------------

class Cells : public QWidget
{
public:
    std::function<void()> changed;
    Cells() { m_grid = new QGridLayout(this); m_grid->setContentsMargins(0, 0, 0, 0); m_grid->setSpacing(4); }
    int rows() const { return m_r; }
    int cols() const { return m_c; }
    void resizeTo(int r, int c, bool system = false)
    {
        QStringList old = texts();
        const int oc = m_c, orr = m_r;
        for (QWidget *w : std::as_const(m_labels)) delete w;
        m_labels.clear();
        for (NumEdit *e : std::as_const(m_cells)) delete e;
        m_cells.clear();
        m_r = r;
        m_c = c;
        for (int i = 0; i < r; ++i)
            for (int j = 0; j < c; ++j) {
                auto *e = new NumEdit;
                e->setAlignment(Qt::AlignCenter);
                e->setMinimumWidth(34);
                e->setStyleSheet("padding:5px 2px");
                e->setPlaceholderText(QStringLiteral("0"));
                e->setAccessibleName(QStringLiteral("%1, %2").arg(i + 1).arg(j + 1));
                // In a system the last column is the right-hand side: it stays there.
                const bool rhs = system && j == c - 1;
                const int from = rhs ? oc - 1 : j;
                if (i < orr && from >= 0 && (rhs || !system || j < oc - 1) && from < oc) e->setText(old.value(i * oc + from));
                m_grid->addWidget(e, i, j * 2);
                connect(e, &QLineEdit::textChanged, this, [this] { if (changed) changed(); });
                connect(e, &QLineEdit::returnPressed, this, [this, i, j] { m_cells[(i * m_c + j + 1) % m_cells.size()]->setFocus(); });
                m_cells.push_back(e);
                if (system) {
                    static const char *const v[] = {"x", "y", "z", "u", "v", "w"};
                    if (j < c - 1) {
                        auto *l = new QLabel(QString::fromLatin1(v[j]) + (j < c - 2 ? QStringLiteral(" +") : QStringLiteral(" =")));
                        m_grid->addWidget(l, i, j * 2 + 1);
                        m_labels.push_back(l);
                    }
                }
            }
        if (changed) changed();
    }
    QStringList texts() const { QStringList t; for (NumEdit *e : m_cells) t << e->text(); return t; }
    void focusFirst() { if (!m_cells.isEmpty()) m_cells[0]->setFocus(); }
    void fill(const QStringList &t) { for (int i = 0; i < m_cells.size() && i < t.size(); ++i) m_cells[i]->setText(t[i]); }
    // On the calculating thread; an empty cell is zero.
    static std::optional<Matrix> read(const QStringList &t, int r, int c, QChar dec, Angle angle, QString *error)
    {
        Matrix m(r, c);
        for (int i = 0; i < t.size(); ++i) {
            if (t[i].trimmed().isEmpty()) continue;
            const Number1 n = readNumber(t[i], dec, angle);
            if (!n.q) { *error = numberError(t[i], n.err); return {}; }
            m.v[i] = *n.q;
            m.approximate |= n.approximate;
        }
        return m;
    }
private:
    QGridLayout *m_grid;
    QVector<NumEdit *> m_cells;
    QVector<QWidget *> m_labels;
    int m_r = 0, m_c = 0;
};

struct Shown { QString text, copy; };
Shown shown(const Q &q) // a fraction when it is short, as in textbooks
{
    if (q.get_den() != 1 && q.get_den() < 1000 && abs(q.get_num()) < 100000) {
        const QString t = QString::fromStdString(q.get_str());
        return {QString(t).replace(u'-', u'−'), t};
    }
    const Value v = fromQ(q);
    return {format(v, App::get().format), plain(v, App::get().format)};
}

class EquationsPage : public FormPage
{
public:
    explicit EquationsPage(QWidget *parent) : FormPage(parent)
    {
        m_kind = choices({"Equation in x", "Linear system, 2 unknowns", "Linear system, 3 unknowns", "Linear system, 4 unknowns", "Linear system, 5 unknowns"}, "Type of equation");
        box->addWidget(m_kind);
        m_edit = field();
        m_edit->setStyleSheet("font-size:20px");
        text("For example: x² − 5x + 6 = 0", [this](const QString &s) { m_edit->setPlaceholderText(s); });
        text("Equation in x", [this](const QString &s) { m_edit->setAccessibleName(s); });
        box->addWidget(m_edit);
        m_cells = new Cells;
        m_cells->changed = [this] { later(); };
        m_cells->hide();
        box->addWidget(m_cells);
        m_message = new QLabel;
        m_message->setWordWrap(true);
        box->addWidget(m_message);
        m_rows = new QVBoxLayout;
        m_rows->setSpacing(0);
        box->addLayout(m_rows);
        box->addStretch(1);
        connect(m_kind, &QComboBox::currentIndexChanged, this, [this](int i) {
            m_edit->setVisible(!i);
            m_cells->setVisible(i);
            if (i) { m_cells->resizeTo(i + 1, i + 2, true); m_cells->focusFirst(); } else m_edit->setFocus();
        });
        connect(m_edit, &QLineEdit::returnPressed, this, [this] { m_asked = true; compute(); });
    }
protected:
    struct Row { QString name; Shown value; };
    void show(const QVector<Row> &rows, const QString &message)
    {
        say(m_message, message);
        shrink(m_rows);
        for (const auto &r : rows) {
            auto *w = new ResultRow(r.name);
            w->strong = rows.size() <= 6;
            w->set(r.value.text, r.value.copy);
            m_rows->addWidget(w);
        }
    }
    void compute() override
    {
        const int kind = m_kind->currentIndex();
        const QChar dec = App::get().decimal();
        const Angle a = App::get().angle;
        const bool asked = std::exchange(m_asked, false);
        App::get().cancel(this);
        if (kind) {
            const QStringList t = m_cells->texts();
            const int r = m_cells->rows(), c = m_cells->cols();
            if (blank(t)) { show({}, T("Write the number that goes with each unknown.")); return; }
            struct Out { QString error; Linear l; QVector<Shown> x; };
            App::get().run(this, [=] {
                Out o;
                if (const auto m = Cells::read(t, r, c, dec, a, &o.error)) { o.l = solveLinear(*m); for (const Q &q : o.l.x) o.x << shown(q); }
                return o;
            }, [=](Out o) {
                if (!o.error.isEmpty()) { show({}, o.error); return; }
                if (o.l.kind == Linear::None) { show({}, T("There is no solution.")); return; }
                if (o.l.kind == Linear::Many) { show({}, T("There are infinitely many solutions.")); return; }
                QVector<Row> rows;
                for (int i = 0; i < o.x.size(); ++i) rows.push_back({QString(QStringLiteral("xyzuvw")[i]) + QStringLiteral(" ="), o.x[i]});
                show(rows, {});
            });
            return;
        }
        const QString text = m_edit->text();
        if (text.trimmed().isEmpty()) { show({}, {}); return; }
        App::get().run(this, [=] { return solve(text, dec, a); }, [=](Solutions s) {
            if (s.err != Err::None) {
                // Half-written equations are not mistakes until Enter is pressed.
                const bool writing = s.err <= Err::Args && !asked;
                show({}, writing ? QString() : s.err == Err::NoResult ? T("I found no real solution, but I cannot be sure there is none.") : errorText(s.err, s.what));
                return;
            }
            if (s.always) { show({}, T("It is true for any x.")); return; }
            if (s.values.isEmpty()) { show({}, T("There is no real solution.")); return; }
            QVector<Row> rows;
            const Format &f = App::get().format;
            for (const Value &v : std::as_const(s.values)) {
                QString t = format(v, f);
                if (!v.fraction.isEmpty() && v.re.more) t = QString(v.fraction).replace(u'-', u'−') + QStringLiteral(" ≈ ") + t;
                rows.push_back({QStringLiteral("x ="), {t, plain(v, f)}});
            }
            show(rows, s.searched ? T("Found by searching: there may be other solutions.") : QString());
        });
    }
private:
    QComboBox *m_kind;
    NumEdit *m_edit;
    Cells *m_cells;
    QLabel *m_message;
    QVBoxLayout *m_rows;
    bool m_asked = false;
};

class MatrixPage : public FormPage
{
public:
    explicit MatrixPage(QWidget *parent) : FormPage(parent)
    {
        m_op = choices({"A × B", "A + B", "A − B", "Determinant of A", "Inverse of A", "Transpose of A", "Rank of A", "Reduced form of A"}, "Operation");
        box->addWidget(m_op);
        for (int i = 0; i < 2; ++i) {
            m_box[i] = new QWidget;
            auto *v = new QVBoxLayout(m_box[i]);
            v->setContentsMargins(0, 0, 0, 0);
            auto *h = new QHBoxLayout;
            auto *name = new QLabel(i ? "B" : "A");
            name->setStyleSheet("font-weight:600;font-size:16px");
            h->addWidget(name);
            h->addStretch(1);
            for (int k = 0; k < 2; ++k) {
                m_size[i][k] = new QSpinBox;
                m_size[i][k]->setRange(1, 6);
                m_size[i][k]->setValue(2);
                m_size[i][k]->setButtonSymbols(QAbstractSpinBox::NoButtons);
                m_size[i][k]->setAlignment(Qt::AlignCenter);
                m_size[i][k]->setFixedWidth(44);
                text(k ? "Columns" : "Rows", [this, i, k](const QString &s) { m_size[i][k]->setAccessibleName(s); m_size[i][k]->setToolTip(s); });
                if (k) h->addWidget(new QLabel(QStringLiteral("×")));
                h->addWidget(m_size[i][k]);
            }
            v->addLayout(h);
            m_cells[i] = new Cells;
            v->addWidget(m_cells[i]);
            box->addWidget(m_box[i]);
            for (int k = 0; k < 2; ++k)
                connect(m_size[i][k], &QSpinBox::valueChanged, this, [this, i] { m_cells[i]->resizeTo(m_size[i][0]->value(), m_size[i][1]->value()); });
            m_cells[i]->resizeTo(2, 2);
            m_cells[i]->changed = [this] { later(); };
        }
        m_message = new QLabel;
        m_message->setWordWrap(true);
        box->addWidget(m_message);
        m_out = new QWidget;
        m_grid = new QGridLayout(m_out);
        m_grid->setContentsMargins(0, 0, 0, 0);
        box->addWidget(m_out);
        m_copy = new QPushButton;
        text("Copy the result", [this](const QString &s) { m_copy->setText(s); });
        connect(m_copy, &QPushButton::clicked, this, [this] { QGuiApplication::clipboard()->setText(m_plain); });
        box->addWidget(m_copy, 0, Qt::AlignRight);
        box->addStretch(1);
        connect(m_op, &QComboBox::currentIndexChanged, this, [this](int i) { m_box[1]->setVisible(i < 3); });
        later();
    }
    void activate() override { m_cells[0]->focusFirst(); }
protected:
    void compute() override
    {
        const int op = m_op->currentIndex();
        const QChar dec = App::get().decimal();
        const QStringList a = m_cells[0]->texts(), b = m_cells[1]->texts();
        const int ar = m_cells[0]->rows(), ac = m_cells[0]->cols(), br = m_cells[1]->rows(), bc = m_cells[1]->cols();
        struct Out { QString error; int cols = 0; QVector<Shown> cells; };
        const Angle angle = App::get().angle;
        auto finish = [=](Out o) {
            shrink(m_grid);
            say(m_message, o.error);
            m_plain.clear();
            for (int i = 0; i < o.cells.size(); ++i) {
                auto *l = new QLabel(o.cells[i].text);
                l->setAlignment(Qt::AlignCenter);
                l->setTextInteractionFlags(Qt::TextSelectableByMouse);
                l->setStyleSheet(o.cells.size() == 1 ? "font-size:26px" : "font-size:15px;padding:4px");
                m_grid->addWidget(l, i / o.cols, i % o.cols);
                m_plain += o.cells[i].copy + (i % o.cols == o.cols - 1 ? u'\n' : u'\t');
            }
            m_copy->setVisible(!o.cells.isEmpty());
        };
        if (blank(a) || (op < 3 && blank(b))) { App::get().cancel(this); finish({T("Fill in the cells. An empty one counts as 0."), 0, {}}); return; }
        App::get().run(this, [=] {
            Out o;
            const auto A = Cells::read(a, ar, ac, dec, angle, &o.error);
            if (!A) return o;
            const auto B = op < 3 ? Cells::read(b, br, bc, dec, angle, &o.error) : Matrix();
            if (!B) return o;
            std::optional<Matrix> r;
            Matrix one(1, 1);
            switch (op) {
            case 0: r = mul(*A, *B); if (!r) o.error = T("A needs as many columns as B has rows."); break;
            case 1: case 2: r = add(*A, *B, op == 1 ? 1 : -1); if (!r) o.error = T("A and B must have the same size."); break;
            case 3: if (const auto d = determinant(*A)) { one.v[0] = *d; r = one; } else o.error = T("The matrix must be square."); break;
            case 4: r = inverse(*A); if (!r) o.error = ar != ac ? T("The matrix must be square.") : T("Its determinant is 0: it has no inverse."); break;
            case 5: r = transpose(*A); break;
            case 6: { int k = 0; reduced(*A, &k); one.v[0] = k; r = one; break; }
            case 7: r = reduced(*A); break;
            }
            if (r) { o.cols = r->cols; for (const Q &q : std::as_const(r->v)) o.cells << shown(q); }
            return o;
        }, finish);
    }
private:
    QComboBox *m_op;
    QWidget *m_box[2], *m_out;
    QSpinBox *m_size[2][2];
    Cells *m_cells[2];
    QLabel *m_message;
    QGridLayout *m_grid;
    QPushButton *m_copy;
    QString m_plain;
};

// ---- money ---------------------------------------------------------------------------------------------

Shown cents(const Q &q) // two decimals, half away from zero
{
    mpz_class n = abs(q.get_num()) * 200 + q.get_den(), d = 2 * q.get_den();
    const mpz_class c = n / d;
    const QString s = QString::fromStdString(c.get_str()).rightJustified(3, u'0');
    const QString whole = s.left(s.size() - 2), rest = App::get().decimal() + s.right(2);
    const bool minus = q < 0 && c != 0;
    return {(minus ? QStringLiteral("−") : QString()) + groupDigits(whole, App::get().format.group) + rest, (minus ? QStringLiteral("-") : QString()) + whole + rest};
}
Q power(const Q &b, unsigned long n)
{
    Q r;
    mpz_pow_ui(r.get_num_mpz_t(), b.get_num_mpz_t(), n);
    mpz_pow_ui(r.get_den_mpz_t(), b.get_den_mpz_t(), n);
    return r;
}

struct MoneyTool {
    const char *name;
    QVector<QPair<const char *, const char *>> in; // label, first value
    QVector<const char *> out;
    std::function<QVector<Q>(const QVector<Q> &, QString &)> f;
    QVector<int> percent; // outputs that are not amounts
};

const QVector<MoneyTool> &moneyTools()
{
    auto months = [](const Q &years, QString &e) -> long {
        const Q m = years * 12;
        if (m.get_den() != 1 || m <= 0 || m > 1200) { e = T("The time must be a whole number of months, up to 100 years."); return 0; }
        return m.get_num().get_si();
    };
    static const QVector<MoneyTool> t{
        {"Tip", {{"Bill", "50"}, {"Tip %", "10"}, {"People", "2"}}, {"Total per person", "Total", "Tip amount"},
         [](const QVector<Q> &v, QString &e) -> QVector<Q> {
             if (v[2] < 1 || v[2].get_den() != 1) { e = T("People must be a whole number from 1."); return {}; }
             const Q tip = v[0] * v[1] / 100;
             return {(v[0] + tip) / v[2], v[0] + tip, tip};
         }, {}},
        {"Discount", {{"Price", "80"}, {"Discount %", "25"}}, {"Final price", "You save"},
         [](const QVector<Q> &v, QString &) -> QVector<Q> { const Q d = v[0] * v[1] / 100; return {v[0] - d, d}; }, {}},
        {"Tax", {{"Amount", "100"}, {"Tax %", "21"}}, {"With tax added", "Tax to add", "Without tax, if it was included", "Tax that was included"},
         [](const QVector<Q> &v, QString &e) -> QVector<Q> {
             if (v[1] <= -100) { e = errorText(Err::Domain); return {}; }
             const Q tax = v[0] * v[1] / 100, net = v[0] / (1 + v[1] / 100);
             return {v[0] + tax, tax, net, v[0] - net};
         }, {}},
        {"Percentages", {{"A", "20"}, {"B", "80"}}, {"A % of B", "A is this % of B", "Change from A to B, in %"},
         [](const QVector<Q> &v, QString &e) -> QVector<Q> {
             if (v[0] == 0 || v[1] == 0) { e = errorText(Err::DivZero); return {}; }
             return {v[0] * v[1] / 100, v[0] / v[1] * 100, (v[1] - v[0]) / abs(v[0]) * 100};
         }, {0, 1, 2}},
        {"Loan", {{"Loan amount", "10000"}, {"Yearly interest %", "6"}, {"Years", "5"}}, {"Monthly payment", "Total to pay", "Total interest"},
         [months](const QVector<Q> &v, QString &e) -> QVector<Q> {
             const long n = months(v[2], e);
             if (!n) return {};
             if (v[1] < 0) { e = errorText(Err::Domain); return {}; }
             const Q r = v[1] / 1200, g = power(1 + r, (unsigned long)n);
             const Q pay = r == 0 ? Q(v[0] / n) : Q(v[0] * r * g / (g - 1));
             return {pay, pay * n, pay * n - v[0]};
         }, {}},
        {"Savings", {{"Starting amount", "1000"}, {"Added every month", "100"}, {"Yearly interest %", "4"}, {"Years", "10"}},
         {"Final amount", "Total put in", "Interest earned"},
         [months](const QVector<Q> &v, QString &e) -> QVector<Q> {
             const long n = months(v[3], e);
             if (!n) return {};
             if (v[2] <= -100) { e = errorText(Err::Domain); return {}; }
             const Q r = v[2] / 1200, g = power(1 + r, (unsigned long)n);
             const Q end = v[0] * g + (r == 0 ? Q(v[1] * n) : Q(v[1] * (g - 1) / r)), in = v[0] + v[1] * n;
             return {end, in, end - in};
         }, {}}};
    return t;
}

class MoneyPage : public FormPage
{
public:
    explicit MoneyPage(QWidget *parent) : FormPage(parent)
    {
        QVector<const char *> names;
        for (const MoneyTool &t : moneyTools()) names << t.name;
        m_tool = choices(names, "Calculation");
        box->addWidget(m_tool);
        auto *stack = new QVBoxLayout;
        box->addLayout(stack);
        for (const MoneyTool &t : moneyTools()) {
            Set s;
            s.box = new QWidget;
            auto *v = new QVBoxLayout(s.box);
            v->setContentsMargins(0, 0, 0, 0);
            for (const auto &i : t.in) { s.in << field(QString::fromLatin1(i.second)); v->addWidget(row(i.first, s.in.last())); }
            v->addSpacing(8);
            for (int i = 0; i < t.out.size(); ++i) { s.out << result(t.out[i], i == 0); v->addWidget(s.out.last()); }
            s.box->setVisible(m_sets.isEmpty());
            stack->addWidget(s.box);
            m_sets << s;
        }
        m_message = new QLabel;
        m_message->setWordWrap(true);
        box->addWidget(m_message);
        m_note = label("Interest is added every month; payments are made at the end of each one.");
        note(m_note);
        box->addWidget(m_note);
        box->addStretch(1);
        connect(m_tool, &QComboBox::currentIndexChanged, this, [this](int i) {
            for (int k = 0; k < m_sets.size(); ++k) m_sets[k].box->setVisible(k == i);
            App::get().settings->setValue("money", i);
            first = m_sets[i].in[0];
            m_note->setVisible(i >= 4);
        });
        m_note->hide();
        m_tool->setCurrentIndex(std::clamp(App::get().settings->value("money", 0).toInt(), 0, int(m_sets.size()) - 1));
        later();
    }
protected:
    void compute() override
    {
        const int at = m_tool->currentIndex();
        QStringList t;
        for (NumEdit *e : m_sets[at].in) t << e->text();
        const QChar dec = App::get().decimal();
        const Angle angle = App::get().angle;
        struct Out { QString error; QVector<Shown> out; };
        App::get().run(this, [=] {
            Out o;
            QVector<Q> v;
            for (const QString &s : t) {
                if (s.trimmed().isEmpty()) return o;
                const Number1 n = readNumber(s, dec, angle);
                if (!n.q) { o.error = numberError(s, n.err); return o; }
                v << *n.q;
            }
            const MoneyTool &m = moneyTools()[at];
            const QVector<Q> r = m.f(v, o.error);
            for (int i = 0; i < r.size(); ++i) {
                if (!m.percent.contains(i)) { o.out << cents(r[i]); continue; }
                const Value x = fromQ(r[i]);
                o.out << Shown{format(x, App::get().format), plain(x, App::get().format)};
            }
            return o;
        }, [=](Out o) {
            say(m_message, o.error);
            for (int i = 0; i < m_sets[at].out.size(); ++i) m_sets[at].out[i]->set(o.out.value(i).text, o.out.value(i).copy);
        });
    }
private:
    struct Set { QWidget *box; QVector<NumEdit *> in; QVector<ResultRow *> out; };
    QComboBox *m_tool;
    QVector<Set> m_sets;
    QLabel *m_message, *m_note;
};

// ---- dates -------------------------------------------------------------------------------------------------

class DateEdit : public QDateEdit
{
public:
    using QDateEdit::QDateEdit;
protected:
    void paintEvent(QPaintEvent *e) override { QDateEdit::paintEvent(e); drawArrow(this); }
};

struct Span { int years, months, days; };
Span between(QDate a, QDate b) // a <= b
{
    int m = (b.year() - a.year()) * 12 + b.month() - a.month();
    if (a.addMonths(m) > b) --m;
    return {m / 12, m % 12, int(a.addMonths(m).daysTo(b))};
}
qint64 weekdays(QDate a, QDate b) // Monday to Friday, from a up to but not including b
{
    const qint64 days = a.daysTo(b);
    qint64 n = days / 7 * 5;
    for (qint64 i = 0; i < days % 7; ++i) n += a.addDays(i).dayOfWeek() <= 5;
    return n;
}

class DatesPage : public FormPage
{
public:
    explicit DatesPage(QWidget *parent) : FormPage(parent)
    {
        m_kind = choices({"Time between two dates", "Add or subtract time", "Age"}, "Calculation");
        box->addWidget(m_kind);
        const QDate today = QDate::currentDate();
        m_a = date(today);
        m_b = date(today.addMonths(1));
        first = m_a;
        m_rowA = row("From", m_a);
        m_rowB = row("To", m_b);
        box->addWidget(m_rowA);
        box->addWidget(m_rowB);
        m_plus = new QWidget;
        auto *v = new QVBoxLayout(m_plus);
        v->setContentsMargins(0, 0, 0, 0);
        m_sign = choices({"Add", "Subtract"}, "Add or subtract time");
        v->addWidget(m_sign);
        static const char *const names[] = {"Years", "Months", "Weeks", "Days"};
        for (int i = 0; i < 4; ++i) {
            m_n[i] = new QSpinBox;
            m_n[i]->setRange(0, i == 3 ? 999999 : 9999);
            m_n[i]->setButtonSymbols(QAbstractSpinBox::NoButtons);
            m_n[i]->setAlignment(Qt::AlignRight);
            connect(m_n[i], &QSpinBox::valueChanged, this, [this] { later(); });
            v->addWidget(row(names[i], m_n[i]));
        }
        box->addWidget(m_plus);
        for (auto &r : m_r) { r = new ResultRow({}); box->addWidget(r); }
        m_r[0]->strong = true;
        box->addStretch(1);
        connect(m_kind, &QComboBox::currentIndexChanged, this, [this] { later(); });
        compute();
    }
protected:
    QDateEdit *date(QDate d)
    {
        auto *e = new DateEdit(d);
        e->setCalendarPopup(true);
        e->setDateRange(QDate(1, 1, 1), QDate(9999, 12, 31));
        QString f = QLocale::system().dateFormat(QLocale::ShortFormat);
        if (!f.contains(u"yyyy")) f.replace(QStringLiteral("yy"), QStringLiteral("yyyy")); // 25 could be any century
        e->setDisplayFormat(f);
        connect(e, &QDateEdit::dateChanged, this, [this] { later(); });
        return e;
    }
    static QString count(qint64 n, const char *one, const char *many)
    {
        Dec d;
        d.digits = QByteArray::number(n);
        d.exp = d.digits.size();
        while (d.digits.endsWith('0')) d.digits.chop(1);
        return format(d, App::get().format) + u' ' + T(n == 1 ? one : many);
    }
    static QString span(const Span &s)
    {
        QStringList l;
        if (s.years) l << count(s.years, "year", "years");
        if (s.months) l << count(s.months, "month", "months");
        if (s.days || l.isEmpty()) l << count(s.days, "day", "days");
        return l.join(QStringLiteral(", "));
    }
    void compute() override
    {
        const int k = m_kind->currentIndex();
        m_rowB->setVisible(k == 0);
        m_plus->setVisible(k == 1);
        m_rowA->findChild<QLabel *>()->setText(k == 2 ? T("Date of birth") : k == 1 ? T("Date") : T("From"));
        const QLocale loc(resolvedLanguage());
        auto put = [this](int i, const QString &l, const QString &v) { m_r[i]->setLabel(l); m_r[i]->set(v); m_r[i]->setVisible(!v.isEmpty()); };
        const QDate a = m_a->date(), b = m_b->date();
        if (k == 0) {
            const QDate lo = std::min(a, b), hi = std::max(a, b);
            const qint64 n = lo.daysTo(hi);
            put(0, T("Days"), count(n, "day", "days"));
            put(1, T("In parts"), span(between(lo, hi)));
            put(2, T("In weeks"), count(n / 7, "week", "weeks") + (n % 7 ? QStringLiteral(", ") + count(n % 7, "day", "days") : QString()));
            put(3, T("Monday to Friday"), count(weekdays(lo, hi), "day", "days"));
        } else if (k == 1) {
            const int s = m_sign->currentIndex() ? -1 : 1;
            const QDate d = a.addMonths(s * (m_n[0]->value() * 12 + m_n[1]->value())).addDays(qint64(s) * (m_n[2]->value() * 7 + m_n[3]->value()));
            const bool ok = d.isValid() && d.year() >= 1 && d.year() <= 9999;
            put(0, T("Result"), ok ? d.toString(m_a->displayFormat()) : T("Out of the calendar"));
            put(1, T("Day of the week"), ok ? loc.dayName(d.dayOfWeek()) : QString());
            put(2, {}, {});
            put(3, {}, {});
        } else {
            const QDate now = QDate::currentDate();
            if (a > now) { put(0, T("Age"), T("Not born yet")); for (int i = 1; i < 4; ++i) put(i, {}, {}); return; }
            const Span s = between(a, now);
            put(0, T("Age"), count(s.years, "year", "years"));
            put(1, T("In parts"), span(s));
            put(2, T("Days lived"), count(a.daysTo(now), "day", "days"));
            QDate birthday = a.addYears(s.years);
            if (birthday < now) birthday = a.addYears(s.years + 1);
            put(3, T("Next birthday"), birthday == now ? T("Today") : count(now.daysTo(birthday), "day", "days"));
        }
    }
private:
    QComboBox *m_kind, *m_sign;
    QDateEdit *m_a, *m_b;
    QWidget *m_rowA, *m_rowB, *m_plus;
    QSpinBox *m_n[4];
    ResultRow *m_r[4];
};

} // namespace

// Built the first time each one is opened: starting up stays quick.
Page *makeToolPage(int mode, QWidget *parent)
{
    switch (mode) {
    case 2: return new StatsPage(parent);
    case 3: return new BasesPage(parent);
    case 4: return new ConvertPage(parent);
    case 5: return new GraphPage(parent);
    case 6: return new EquationsPage(parent);
    case 7: return new MatrixPage(parent);
    case 8: return new MoneyPage(parent);
    default: return new DatesPage(parent);
    }
}
