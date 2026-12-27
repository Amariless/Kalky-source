#include "window.h"
#include "desktopcolors.h"
#include <QtNetwork>
#include <QtWidgets>

using namespace calc;

namespace {

struct Fun { const char *insert, *name; };
const QVector<Fun> functionList{
    {"sin(", "Sine"}, {"cos(", "Cosine"}, {"tan(", "Tangent"}, {"asin(", "Arcsine"}, {"acos(", "Arccosine"}, {"atan(", "Arctangent"},
    {"sinh(", "Hyperbolic sine"}, {"cosh(", "Hyperbolic cosine"}, {"tanh(", "Hyperbolic tangent"},
    {"asinh(", "Inverse hyperbolic sine"}, {"acosh(", "Inverse hyperbolic cosine"}, {"atanh(", "Inverse hyperbolic tangent"},
    {"ln(", "Natural logarithm"}, {"log(", "Logarithm: number; base (10)"}, {"log2(", "Logarithm in base 2"}, {"exp(", "e to the power of"},
    {"√(", "Square root"}, {"∛(", "Cube root"}, {"root(", "Root: number; degree"}, {"abs(", "Absolute value"}, {"sign(", "Sign: −1, 0 or 1"},
    {"round(", "Round: number; decimals"}, {"floor(", "Round down"}, {"ceil(", "Round up"}, {"trunc(", "Whole part"}, {"frac(", "Decimal part"},
    {"mod(", "Remainder: number; divisor"}, {"gcd(", "Greatest common divisor"}, {"lcm(", "Least common multiple"},
    {"min(", "Smallest"}, {"max(", "Largest"}, {"nCr(", "Combinations: total; chosen"}, {"nPr(", "Permutations: total; chosen"}, {"gamma(", "Gamma function"},
    {"φ", "Golden ratio"}};
// CODATA 2022 (physics.nist.gov/constants), IAU for astronomy.
struct Constant { const char *symbol, *value, *unit, *name; };
const QVector<Constant> constantList{
    {"c", "299792458", "m/s", "Speed of light"}, {"g", "9.80665", "m/s²", "Standard gravity"}, {"G", "6.67430E-11", "m³/(kg·s²)", "Gravitational constant"},
    {"h", "6.62607015E-34", "J·s", "Planck constant"}, {"ħ", "1.054571817E-34", "J·s", "Reduced Planck constant"},
    {"e", "1.602176634E-19", "C", "Elementary charge"}, {"mₑ", "9.1093837139E-31", "kg", "Electron mass"}, {"mₚ", "1.67262192595E-27", "kg", "Proton mass"},
    {"mₙ", "1.67492750056E-27", "kg", "Neutron mass"}, {"u", "1.66053906892E-27", "kg", "Atomic mass unit"}, {"Nᴀ", "6.02214076E23", "1/mol", "Avogadro constant"},
    {"k", "1.380649E-23", "J/K", "Boltzmann constant"}, {"R", "8.314462618", "J/(mol·K)", "Gas constant"}, {"F", "96485.33212", "C/mol", "Faraday constant"},
    {"ε₀", "8.8541878188E-12", "F/m", "Vacuum permittivity"}, {"μ₀", "1.25663706127E-6", "N/A²", "Vacuum permeability"},
    {"σ", "5.670374419E-8", "W/(m²·K⁴)", "Stefan–Boltzmann constant"}, {"α", "7.2973525643E-3", "", "Fine-structure constant"},
    {"R∞", "10973731.568157", "1/m", "Rydberg constant"}, {"a₀", "5.29177210544E-11", "m", "Bohr radius"}, {"b", "2.897771955E-3", "m·K", "Wien displacement constant"},
    {"atm", "101325", "Pa", "Standard atmosphere"}, {"au", "149597870700", "m", "Astronomical unit"}, {"ly", "9460730472580800", "m", "Light-year"}};

enum { Main = Qt::UserRole, Small, Payload };

class TwoLines : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    bool right = true;
    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override { return {100, 50}; }
    void paint(QPainter *p, const QStyleOptionViewItem &o, const QModelIndex &i) const override
    {
        const Look &l = look();
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        const bool sel = o.state & QStyle::State_Selected && o.state & QStyle::State_HasFocus, over = o.state & QStyle::State_MouseOver;
        const QRect r = o.rect.adjusted(2, 1, -2, -1);
        if (sel || over) {
            QColor c = l.text;
            c.setAlpha(sel ? 40 : 18);
            p->setPen(Qt::NoPen);
            p->setBrush(c);
            p->drawRoundedRect(r, 5, 5);
        }
        const QRect in = r.adjusted(8, 4, -8, -4);
        const auto side = right ? Qt::AlignRight : Qt::AlignLeft;
        QFont f = o.font;
        f.setPixelSize(12);
        p->setFont(f);
        p->setPen(l.dim);
        p->drawText(in, side | (right ? Qt::AlignTop : Qt::AlignBottom), QFontMetrics(f).elidedText(i.data(Small).toString(), right ? Qt::ElideLeft : Qt::ElideRight, in.width()));
        f.setPixelSize(17);
        p->setFont(f);
        p->setPen(l.text);
        p->drawText(in, side | (right ? Qt::AlignBottom : Qt::AlignTop), QFontMetrics(f).elidedText(i.data(Main).toString(), Qt::ElideRight, in.width()));
        p->restore();
    }
};

// A small calculator drawn in a look, to choose it by eye.
class LookCard : public QAbstractButton
{
public:
    LookCard(Look::Kind k, QWidget *parent = nullptr) : QAbstractButton(parent), kind(k)
    {
        setCheckable(true);
        setAutoExclusive(true);
        setAttribute(Qt::WA_Hover);
        setCursor(Qt::PointingHandCursor);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setText(lookName(k));
        connect(&App::get(), &App::languageChanged, this, [this] { setText(lookName(kind)); });
        connect(&App::get(), &App::lookChanged, this, [this] { m_look = shown(); update(); });
        connect(&App::get(), &App::formatChanged, this, [this] { update(); });
        m_look = shown();
    }
    const Look::Kind kind;
    QSize sizeHint() const override { return {120, 142}; }
    QSize minimumSizeHint() const override { return {62, 142}; }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const Look &l = m_look;
        const QRectF card(4, 4, width() - 8, height() - 28);
        p.setPen(QPen(look().line, 1));
        p.setBrush(l.window);
        p.drawRoundedRect(card, 8, 8);
        const QRectF screen(card.x() + 8, card.y() + 8, card.width() - 16, 26);
        p.setPen(Qt::NoPen);
        p.setBrush(l.display);
        p.drawRoundedRect(screen, 3, 3);
        QFont f = font();
        if (kind == Look::Pocket || kind == Look::Fluorescent) {
            f = QFont(segmentFamily());
            f.setPixelSize(12);
        } else f.setPixelSize(16);
        p.setFont(f);
        p.setPen(l.onDisplay);
        p.drawText(screen.adjusted(4, 0, -5, 0), Qt::AlignRight | Qt::AlignVCenter, QStringLiteral("0") + App::get().decimal() + u'3');
        static const char *const keys[] = {"7", "8", "9", "÷", "4", "5", "6", "×", "1", "2", "3", "="};
        const qreal w = (card.width() - 14) / 4, h = (card.height() - 46) / 3;
        QFont k = font();
        k.setPixelSize(10);
        for (int i = 0; i < 12; ++i) {
            const auto role = i == 11 ? Key::Equals : i % 4 == 3 ? Key::Operator : Key::Digit;
            Key::paintKey(p, QRectF(card.x() + 7 + (i % 4) * w, card.y() + 40 + (i / 4) * h, w, h), l, role, QString::fromUtf8(keys[i]), k, false, false, false, false);
        }
        if (isChecked() || hasFocus()) {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(isChecked() ? palette().color(QPalette::Link) : look().dim, isChecked() ? 3 : 2));
            p.drawRoundedRect(card.adjusted(-2, -2, 2, 2), 10, 10);
        }
        QFont n = font();
        n.setPixelSize(12);
        n.setWeight(isChecked() ? QFont::DemiBold : QFont::Normal);
        p.setFont(n);
        p.setPen(look().text);
        p.drawText(QRect(0, height() - 22, width(), 20), Qt::AlignCenter, QFontMetrics(n).elidedText(text(), Qt::ElideRight, width()));
    }
private:
    Look shown() const { return makeLook(kind, App::get().settings->value("theme", "system").toString()); }
    Look m_look; // finding out the system's theme reads files: not while painting
};

QWidget *lookCards(QWidget *context)
{
    auto *w = new QWidget;
    auto *g = new QGridLayout(w);
    g->setContentsMargins(0, 0, 0, 0);
    g->setSpacing(6);
    for (int i = 0; i < 4; ++i) {
        auto *c = new LookCard(Look::Kind(i));
        c->setChecked(App::get().settings->value("look", 0).toInt() == i);
        g->addWidget(c, 0, i);
        QObject::connect(c, &QAbstractButton::clicked, context, [i] { App::get().settings->setValue("look", i); App::get().reload(); });
    }
    return w;
}

QString firstSum()
{
    const QChar d = App::get().decimal();
    return QStringLiteral("0") + d + QStringLiteral("1 + 0") + d + QStringLiteral("2 = 0") + d + u'3';
}

class MenuButton : public QToolButton // with the arrow that says it opens
{
protected:
    void paintEvent(QPaintEvent *e) override { QToolButton::paintEvent(e); drawArrow(this); }
};

constexpr int Round = 10; // the window's corners

// A message in the window's own style: no system frame, moved from anywhere.
class Message : public QMessageBox
{
public:
    Message(const QString &title, const QString &text, StandardButton button, QWidget *parent)
        : QMessageBox(NoIcon, title, QStringLiteral("<h3>") + title + QStringLiteral("</h3>") + text, button, parent, Qt::Dialog | Qt::FramelessWindowHint)
    {
        this->button(button)->setText(T(button == Cancel ? "Cancel" : "Close"));
        this->button(button)->setIcon({});
        setAttribute(Qt::WA_TranslucentBackground);
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(look().line);
        p.setBrush(look().window);
        p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), Round - 0.5, Round - 0.5);
    }
    void mousePressEvent(QMouseEvent *e) override { if (e->button() == Qt::LeftButton && windowHandle()) windowHandle()->startSystemMove(); }
};

struct Option { const char *text, *value; };
// A list bound to a setting.
QComboBox *setting(const char *key, const char *fallback, const QVector<Option> &options, const char *name, QWidget *context, bool translate = true)
{
    auto *c = combo({}, T(name));
    const QString now = App::get().settings->value(key, fallback).toString();
    for (const Option &o : options) {
        c->addItem(translate || !*o.value ? T(o.text) : QString::fromUtf8(o.text), QString::fromLatin1(o.value));
        if (now == QLatin1String(o.value)) c->setCurrentIndex(c->count() - 1);
    }
    QObject::connect(c, &QComboBox::currentIndexChanged, context, [c, key] {
        App::get().settings->setValue(key, c->currentData());
        App::get().reload();
    });
    return c;
}
const QVector<Option> languageOptions{{"Automatic (%1)", ""}, {"Español", "es"}, {"English", "en"}, {"Português", "pt"},
                                      {"Français", "fr"}, {"Deutsch", "de"}, {"Italiano", "it"}};
// "Automatic (Español)": says which one it is.
QComboBox *languageSetting(QWidget *context)
{
    auto *c = setting("language", "", languageOptions, "Language", context, false);
    c->setItemText(0, c->itemText(0).arg(c->itemText(c->findData(systemLanguage()))));
    return c;
}
const QVector<Option> numberOptions{{"As in the system", "system"}, {"1,234.56", "point"}, {"1.234,56", "comma"}};
const QVector<Option> themeOptions{{"Follow the system", "system"}, {"Light", "light"}, {"Dark", "dark"}, {"Desktop colours", "desktop"}};

class TitleButton : public QAbstractButton
{
public:
    explicit TitleButton(const char *picture) : picture(picture) { setFocusPolicy(Qt::NoFocus); setAttribute(Qt::WA_Hover); setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding); }
    QString picture;
    QSize sizeHint() const override { return {34, 40}; }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        const Look &l = look();
        const bool closing = picture == u"close", over = underMouse() || isDown();
        if (over) {
            QColor c = closing ? QColor(isDown() ? 0xC50F1F : 0xE81123) : l.text;
            if (!closing) c.setAlpha(isDown() ? 50 : 28);
            p.fillRect(rect(), c);
        }
        ::icon(picture, over && closing ? QColor(Qt::white) : l.text).paint(&p, QRect((width() - 18) / 2, (height() - 18) / 2, 18, 18));
    }
};

} // namespace

// The top row is the title bar: the window is moved from its empty space.
class TitleBar : public QWidget
{
public:
    explicit TitleBar(QWidget *window)
    {
        for (TitleButton *b : {&minimize, &maximize, &close}) b->setParent(this);
        connect(&minimize, &QAbstractButton::clicked, window, &QWidget::showMinimized);
        connect(&maximize, &QAbstractButton::clicked, this, [this] { toggle(); });
        connect(&close, &QAbstractButton::clicked, window, &QWidget::close);
    }
    void retranslate()
    {
        const bool big = window()->isMaximized();
        maximize.picture = big ? "restore" : "maximize";
        const QPair<QWidget *, QString> names[]{{&minimize, T("Minimize")}, {&maximize, big ? T("Restore the window") : T("Maximize")}, {&close, T("Close")}};
        for (const auto &[b, t] : names) { b->setToolTip(t); b->setAccessibleName(t); }
        update();
    }
    TitleButton minimize{"minus"}, maximize{"maximize"}, close{"close"};
    QString title; // while the mode button is away
protected:
    void paintEvent(QPaintEvent *) override
    {
        if (title.isEmpty()) return;
        QPainter p(this);
        QFont f = font();
        f.setPixelSize(14);
        f.setWeight(QFont::DemiBold);
        p.setFont(f);
        p.setPen(look().text);
        p.drawText(rect().adjusted(18, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, title);
    }
    void mousePressEvent(QMouseEvent *e) override { m_down = e->button() == Qt::LeftButton; m_from = e->pos(); }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        // Only once the pointer travels, so that a double click still arrives.
        if (!m_down || (e->pos() - m_from).manhattanLength() < 4 || !window()->windowHandle()) return;
        m_down = false;
        window()->windowHandle()->startSystemMove();
    }
    void mouseReleaseEvent(QMouseEvent *) override { m_down = false; }
    void mouseDoubleClickEvent(QMouseEvent *e) override { m_down = false; if (e->button() == Qt::LeftButton) toggle(); }
private:
    void toggle() { window()->isMaximized() ? window()->showNormal() : window()->showMaximized(); }
    bool m_down = false;
    QPoint m_from;
};

// A ring over the window's border: it resizes the window, cuts the corners off
// whatever lies below, and draws the line around it.
class Edges : public QWidget
{
public:
    explicit Edges(QWidget *window) : QWidget(window) { setMouseTracking(true); }
    void place()
    {
        setGeometry(parentWidget()->rect());
        setMask(QRegion(rect()) - QRegion(rect().adjusted(Wide, Wide - 1, -Wide, -Wide)));
        raise();
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QPainterPath out;
        out.addRect(rect());
        out.addRoundedRect(rect(), Round, Round);
        p.setCompositionMode(QPainter::CompositionMode_DestinationOut);
        p.fillPath(out, Qt::black);
        p.setCompositionMode(QPainter::CompositionMode_SourceOver);
        p.setPen(look().line);
        p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), Round - 0.5, Round - 0.5);
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        const Qt::Edges at = edges(e->pos());
        const bool side = at & (Qt::LeftEdge | Qt::RightEdge), end = at & (Qt::TopEdge | Qt::BottomEdge);
        const bool falling = at == (Qt::LeftEdge | Qt::TopEdge) || at == (Qt::RightEdge | Qt::BottomEdge);
        setCursor(side && end ? (falling ? Qt::SizeFDiagCursor : Qt::SizeBDiagCursor) : side ? Qt::SizeHorCursor : Qt::SizeVerCursor);
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button() == Qt::LeftButton && window()->windowHandle()) window()->windowHandle()->startSystemResize(edges(e->pos()));
    }
private:
    enum { Wide = 5, Corner = 14 };
    Qt::Edges edges(QPoint p) const // near a corner, both sides
    {
        Qt::Edges at;
        const bool end = p.y() < Wide || p.y() >= height() - Wide, side = p.x() < Wide || p.x() >= width() - Wide;
        const int x = end ? Corner : Wide, y = side ? Corner : Wide;
        if (p.x() < x) at |= Qt::LeftEdge; else if (p.x() >= width() - x) at |= Qt::RightEdge;
        if (p.y() < y) at |= Qt::TopEdge; else if (p.y() >= height() - y) at |= Qt::BottomEdge;
        return at;
    }
};

// ---- window -----------------------------------------------------------------------------

Window::Window()
{
    setWindowTitle(QStringLiteral("Kalky"));
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground); // for the corners
    m_history = new History(this);
    m_center = new QWidget;
    setCentralWidget(m_center);
    auto *box = new QVBoxLayout(m_center);
    box->setContentsMargins(0, 0, 0, 0);
    box->setSpacing(0);

    m_bar = new TitleBar(this);
    setMenuWidget(m_bar);
    auto *bar = new QHBoxLayout(m_bar);
    bar->setContentsMargins(0, 0, 0, 0);
    bar->setSpacing(0);
    bar->addSpacing(8);
    m_modeButton = new MenuButton;
    m_modeButton->setPopupMode(QToolButton::InstantPopup);
    m_modeButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_modeButton->setStyleSheet("font-size:15px;font-weight:600;padding-right:28px");
    m_historyButton = new QToolButton;
    m_historyButton->setCheckable(true);
    connect(m_historyButton, &QToolButton::clicked, this, [this] { openPanel(m_panel == 0 ? -1 : 0); });
    m_menuButton = new QToolButton;
    m_menuButton->setPopupMode(QToolButton::InstantPopup);
    for (QToolButton *b : {m_historyButton, m_menuButton}) { b->setFixedWidth(36); b->setStyleSheet("padding:6px 5px"); }
    for (QToolButton *b : {m_modeButton, m_historyButton, m_menuButton}) b->setIconSize({20, 20});
    bar->addWidget(m_modeButton);
    bar->addSpacing(14); // always somewhere to hold it
    bar->addStretch(1);
    bar->addWidget(m_historyButton);
    bar->addWidget(m_menuButton);
    bar->addSpacing(4);
    for (QWidget *b : {static_cast<QWidget *>(&m_bar->minimize), static_cast<QWidget *>(&m_bar->maximize), static_cast<QWidget *>(&m_bar->close)}) bar->addWidget(b);
    m_edges = new Edges(this);

    m_stack = new QStackedWidget;
    box->addWidget(m_stack, 1);
    m_calc = new CalcPage(m_history);
    m_stack->addWidget(m_calc);
    m_tools.fill(nullptr, modes().size());
    connect(m_calc, &CalcPage::wantFunctions, this, [this] { openPanel(m_panel == 1 ? -1 : 1); });

    // The panel lies over the page, or beside it when there is room.
    m_side = new QWidget(m_center);
    m_side->setAutoFillBackground(true);
    m_side->hide();
    auto *s = new QVBoxLayout(m_side);
    s->setContentsMargins(8, 6, 8, 8);
    auto *head = new QHBoxLayout;
    m_sideTitle = new QLabel;
    m_sideTitle->setStyleSheet("font-size:15px;font-weight:600;padding-left:6px");
    m_clear = new QToolButton;
    connect(m_clear, &QToolButton::clicked, this, [this] {
        Message ask(T("Clear history"), T("Delete every calculation in the history? This cannot be undone."), QMessageBox::Cancel, this);
        auto *yes = ask.addButton(T("Delete all"), QMessageBox::AcceptRole);
        ask.exec();
        if (ask.clickedButton() == yes) m_history->clear();
    });
    auto *close = new QToolButton;
    close->setObjectName("closePanel");
    connect(close, &QToolButton::clicked, this, [this] { openPanel(-1); });
    head->addWidget(m_sideTitle);
    head->addStretch(1);
    head->addWidget(m_clear);
    head->addWidget(close);
    s->addLayout(head);
    m_search = new QLineEdit;
    s->addWidget(m_search);
    m_sideEmpty = new QLabel;
    m_sideEmpty->setWordWrap(true);
    m_sideEmpty->setAlignment(Qt::AlignCenter);
    s->addWidget(m_sideEmpty, 1);
    m_list = new QListWidget;
    m_list->setItemDelegate(new TwoLines(m_list));
    m_list->setUniformItemSizes(true);
    m_list->setMouseTracking(true);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setContextMenuPolicy(Qt::CustomContextMenu);
    s->addWidget(m_list, 1);
    auto use = [this](QListWidgetItem *i) {
        if (!i) return;
        const int which = m_panel;
        // When the panel covers the page there is nothing more to see in it.
        if (m_side->width() >= m_center->width() - 2) openPanel(-1);
        if (which == 0) {
            const int at = i->data(Payload).toInt();
            if (at >= m_history->items.size()) return;
            if (page() != m_calc || m_stack->currentWidget() != m_calc) setMode(m_mode < 2 ? m_mode : 0);
            m_calc->useEntry(m_history->items[at]);
        } else {
            const QString t = i->data(Payload).toString();
            if (m_stack->currentWidget() != page()) setMode(m_mode); // Settings was open
            if (!page()->insertText(t)) { setMode(1); m_calc->insertText(t); }
        }
    };
    connect(m_list, &QListWidget::itemClicked, this, use);
    connect(m_search, &QLineEdit::textChanged, this, [this] {
        const QString q = m_search->text();
        bool any = false;
        for (int i = 0; i < m_list->count(); ++i) {
            auto *it = m_list->item(i);
            const bool hit = it->data(Main).toString().contains(q, Qt::CaseInsensitive) || it->data(Small).toString().contains(q, Qt::CaseInsensitive);
            it->setHidden(!hit);
            if (hit && !any) { m_list->setCurrentItem(it); any = true; }
        }
        if (m_panel == 1 || m_list->count()) { m_sideEmpty->setText(T("Nothing found")); m_sideEmpty->setVisible(!any); m_list->setVisible(any); }
    });
    connect(m_search, &QLineEdit::returnPressed, this, [this, use] { use(m_list->currentItem()); });
    auto *enter = new QShortcut(Qt::Key_Return, m_list, nullptr, nullptr, Qt::WidgetShortcut);
    connect(enter, &QShortcut::activated, this, [this, use] { use(m_list->currentItem()); });
    auto *del = new QShortcut(Qt::Key_Delete, m_list, nullptr, nullptr, Qt::WidgetShortcut);
    connect(del, &QShortcut::activated, this, [this] {
        if (m_panel == 0 && m_list->currentItem()) {
            const int row = m_list->currentRow();
            m_history->remove(m_list->currentItem()->data(Payload).toInt());
            m_list->setCurrentRow(std::min(row, m_list->count() - 1));
        }
    });
    connect(m_list, &QWidget::customContextMenuRequested, this, [this, use](const QPoint &pos) {
        auto *i = m_list->itemAt(pos);
        if (!i || m_panel != 0) return;
        const int at = i->data(Payload).toInt();
        const Entry e = m_history->items.value(at);
        QMenu m;
        m.addAction(T("Use the result"), this, [use, i] { use(i); });
        m.addAction(T("Edit the calculation"), this, [this, e] { openPanel(-1); if (m_mode > 1) setMode(0); m_calc->setText(History::localExpr(e)); m_calc->activate(); });
        m.addSeparator();
        m.addAction(T("Copy the result"), this, [e] { QGuiApplication::clipboard()->setText(plain(e.value, App::get().format)); });
        m.addAction(T("Copy the calculation"), this, [e] { QGuiApplication::clipboard()->setText(History::localExpr(e) + QStringLiteral(" = ") + plain(e.value, App::get().format)); });
        m.addSeparator();
        m.addAction(T("Delete"), this, [this, at] { m_history->remove(at); });
        m.exec(m_list->viewport()->mapToGlobal(pos));
    });
    connect(m_history, &History::changed, this, [this] { if (m_panel == 0) fillHistory(); });
    connect(&App::get(), &App::formatChanged, this, [this] { if (m_panel >= 0) openPanel(m_panel); });
    connect(&App::get(), &App::languageChanged, this, &Window::retranslate);
    connect(&App::get(), &App::lookChanged, this, &Window::retranslate);
    // A new language needs new widgets. Later: this comes from one of them.
    connect(&App::get(), &App::languageChanged, this, [this] {
        if (!m_settings) return;
        const bool visible = m_stack->currentWidget() == m_settings;
        m_stack->removeWidget(m_settings);
        m_settings->deleteLater();
        m_settings = nullptr;
        if (visible) showSettings();
    }, Qt::QueuedConnection);

    for (int i = 0; i < modes().size(); ++i)
        connect(new QShortcut(QKeySequence(Qt::CTRL | Qt::Key(Qt::Key_0 + (i + 1) % 10)), this), &QShortcut::activated, this, [this, i] { setMode(i); });
    connect(new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_H), this), &QShortcut::activated, this, [this] { openPanel(m_panel == 0 ? -1 : 0); });
    connect(new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_F), this), &QShortcut::activated, this, [this] { openPanel(m_panel == 1 ? -1 : 1); });
    connect(new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Comma), this), &QShortcut::activated, this, [this] { showSettings(); });
    connect(new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Q), this), &QShortcut::activated, this, [this] { this->close(); });
    connect(new QShortcut(QKeySequence(Qt::Key_F8), this), &QShortcut::activated, this, [] { App::get().setAngle(Angle((int(App::get().angle) + 1) % 3)); });
    connect(new QShortcut(QKeySequence(Qt::Key_F10), this), &QShortcut::activated, m_modeButton, &QToolButton::showMenu);
    auto *esc = new QShortcut(Qt::Key_Escape, this);
    connect(esc, &QShortcut::activated, this, [this] {
        if (m_panel >= 0) openPanel(-1);
        else if (m_settings && m_stack->currentWidget() == m_settings) setMode(m_mode);
    });

    QSettings *set = App::get().settings;
    const QRect screen = QGuiApplication::primaryScreen()->availableGeometry();
    setMinimumSize(std::min(390, screen.width()), std::min(430, screen.height()));
    QSize size = set->value("size", QSize(430, 610)).toSize();
    size = size.expandedTo(minimumSize()).boundedTo({screen.width(), screen.height() - 40});
    resize(size);

    const QString mode = set->value("mode", "basic").toString();
    int at = 0;
    for (int i = 0; i < modes().size(); ++i) if (mode == QLatin1String(modes()[i].id)) at = i;
    retranslate();
    setMode(at);
    placeFrame();
    if (!set->value("welcomed", false).toBool()) welcome();
    // Everything that can wait, waits until the window is on screen.
    QTimer::singleShot(300, this, [this] {
        auto *w = new desktop::Watcher(this);
        connect(w, &desktop::Watcher::changed, this, [] { App::get().reload(); });
    });
    QTimer::singleShot(4000, this, &Window::checkUpdates);
}

Page *Window::page() const { return m_mode < 2 ? m_calc : m_tools[m_mode]; }

void Window::setMode(int i)
{
    m_mode = i;
    if (i < 2) m_calc->setScientific(i == 1);
    else if (!m_tools[i]) { m_tools[i] = makeToolPage(i, nullptr); m_stack->addWidget(m_tools[i]); }
    m_stack->setCurrentWidget(page());
    page()->activate();
    App::get().settings->setValue("mode", QString::fromLatin1(modes()[i].id));
    m_modeButton->setText(T(modes()[i].name));
    m_modeButton->setIcon(icon(modes()[i].icon, look().text));
    fitMode();
    placePanel();
}

void Window::buildMenu()
{
    delete m_modeButton->menu();
    auto *m = new QMenu(m_modeButton);
    for (int i = 0; i < modes().size(); ++i) {
        if (i == 2 || i == 5 || i == 8) m->addSeparator();
        auto *a = m->addAction(icon(modes()[i].icon, palette().color(QPalette::Text)), T(modes()[i].name), this, [this, i] { setMode(i); });
        a->setShortcut(QKeySequence(Qt::CTRL | Qt::Key(Qt::Key_0 + (i + 1) % 10)));
        a->setShortcutContext(Qt::WidgetShortcut); // shown here; the window's own does the work
    }
    m_modeButton->setMenu(m);
    delete m_menuButton->menu();
    auto *o = new QMenu(m_menuButton);
    auto shown = [](QAction *a, const QKeySequence &k) { a->setShortcut(k); a->setShortcutContext(Qt::WidgetShortcut); };
    shown(o->addAction(T("Functions and constants"), this, [this] { openPanel(1); }), Qt::CTRL | Qt::Key_F);
    shown(o->addAction(T("Settings"), this, [this] { showSettings(); }), Qt::CTRL | Qt::Key_Comma);
    o->addSeparator();
    o->addAction(T("Keyboard"), this, [this] {
        Message b(T("Keyboard"), QStringLiteral("<table cellspacing=6>")
            + [] {
                  QString r;
                  const QVector<QPair<const char *, const char *>> k{{"Enter, =", "Calculate"}, {"Esc", "Clear"}, {"↑ ↓", "Earlier calculations"}, {"Ctrl+C", "Copy the result"},
                      {"Ctrl+1 … Ctrl+0", "Change mode"}, {"Ctrl+H", "History"}, {"Ctrl+F", "Functions and constants"}, {"F8", "Degrees, radians or gradians"}, {"F10", "Mode menu"}, {"Ctrl+,", "Settings"}};
                  for (const auto &x : k) r += QStringLiteral("<tr><td><b>%1</b></td><td>%2</td></tr>").arg(QString::fromUtf8(x.first), T(x.second));
                  return r;
              }() + QStringLiteral("</table>"), QMessageBox::Close, this);
        b.exec();
    });
    o->addAction(T("About Kalky"), this, [this] {
        Message b(T("About Kalky"),
            QStringLiteral("<p>Kalky %1</p><p>%2</p><p><a href=\"https://github.com/Amariless/Kalky\">github.com/Amariless/Kalky</a><br>GPL-3.0-or-later</p><p>%3</p>")
                .arg(QStringLiteral(KALKY_VERSION), T("A complete calculator that stays calm."),
                     T("Calculates with %1. Segment display font: %2. Exchange rates: %3.").arg(QStringLiteral("libqalculate"), QStringLiteral("DSEG"), QStringLiteral("Exchange Rate API"))),
            QMessageBox::Close, this);
        b.exec();
    });
    m_menuButton->setMenu(o);
}

// The mode's icon only shows when its whole name fits next to it.
void Window::fitMode()
{
    m_modeButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    if (m_bar->sizeHint().width() > width() - 2) m_modeButton->setToolButtonStyle(Qt::ToolButtonTextOnly);
}

void Window::retranslate()
{
    const Look &l = look();
    buildMenu();
    m_modeButton->setText(T(modes()[m_mode].name));
    m_modeButton->setIcon(icon(modes()[m_mode].icon, l.text));
    m_modeButton->setAccessibleName(T("Mode"));
    m_modeButton->setToolTip(T("Mode") + QStringLiteral(" (F10)"));
    m_historyButton->setIcon(icon("history", l.text));
    m_historyButton->setAccessibleName(T("History"));
    m_historyButton->setToolTip(T("History") + QStringLiteral(" (Ctrl+H)"));
    m_menuButton->setIcon(icon("menu", l.text));
    m_menuButton->setAccessibleName(T("Menu"));
    m_menuButton->setToolTip(T("Menu"));
    auto *c = m_side->findChild<QToolButton *>("closePanel");
    c->setIcon(icon("close", l.text));
    c->setAccessibleName(T("Close"));
    c->setToolTip(T("Close"));
    m_clear->setText(T("Clear"));
    m_search->setPlaceholderText(T("Search"));
    m_search->setAccessibleName(T("Search"));
    m_bar->retranslate();
    fitMode();
}

void Window::openPanel(int which)
{
    const bool same = which == m_panel;
    m_panel = which;
    m_historyButton->setChecked(which == 0);
    if (which < 0) {
        m_side->hide();
        placePanel();
        page()->activate();
        return;
    }
    static_cast<TwoLines *>(m_list->itemDelegate())->right = which == 0;
    m_sideTitle->setText(which ? T("Functions and constants") : T("History"));
    if (!same) { QSignalBlocker b(m_search); m_search->clear(); }
    if (which) fillFunctions(); else fillHistory();
    m_side->show();
    m_side->raise();
    placePanel();
    if (!same) { if (which || m_list->count() > 6) m_search->setFocus(); else m_list->setFocus(); }
}

void Window::fillHistory()
{
    m_list->clear();
    const QVector<Entry> &h = m_history->items;
    for (int i = int(h.size()) - 1; i >= 0; --i) {
        auto *it = new QListWidgetItem(m_list);
        it->setData(Main, format(h[i].value, App::get().format));
        it->setData(Small, History::localExpr(h[i]) + QStringLiteral(" ="));
        it->setData(Qt::AccessibleTextRole, it->data(Small).toString() + u' ' + it->data(Main).toString());
        it->setData(Payload, i);
    }
    const bool any = !h.isEmpty();
    m_sideEmpty->setText(T("What you calculate stays here, on this computer. Click a result to use it again."));
    m_sideEmpty->setVisible(!any);
    m_list->setVisible(any);
    m_clear->setVisible(any);
    m_search->setVisible(h.size() > 6);
    if (any) m_list->setCurrentRow(0);
}

void Window::fillFunctions()
{
    m_list->clear();
    for (const Fun &f : functionList) {
        auto *it = new QListWidgetItem(m_list);
        it->setData(Main, QString::fromUtf8(f.insert) + (QString::fromUtf8(f.insert).endsWith(u'(') ? QStringLiteral(")") : QString()));
        it->setData(Small, T(f.name));
        it->setData(Payload, QString::fromUtf8(f.insert));
        it->setData(Qt::AccessibleTextRole, T(f.name));
    }
    for (const Constant &c : constantList) {
        auto *it = new QListWidgetItem(m_list);
        QString v = QString::fromLatin1(c.value).replace(u'.', App::get().decimal());
        it->setData(Main, T(c.name));
        it->setData(Small, QString::fromUtf8(c.symbol) + QStringLiteral(" = ") + v + u' ' + QString::fromUtf8(c.unit));
        it->setData(Payload, v.replace(u'-', u'−'));
        it->setData(Qt::AccessibleTextRole, T(c.name));
    }
    m_sideEmpty->hide();
    m_list->show();
    m_clear->hide();
    m_search->show();
    m_list->setCurrentRow(0);
    if (!m_search->text().isEmpty()) Q_EMIT m_search->textChanged(m_search->text());
}

void Window::placePanel()
{
    auto *box = static_cast<QVBoxLayout *>(m_center->layout());
    const int w = m_center->width(), h = m_center->height();
    const bool beside = w >= 700, open = m_panel >= 0;
    const int side = 290;
    box->setContentsMargins(0, 0, open && beside ? side : 0, 0);
    // Covering, it leaves the display in sight.
    const int top = beside ? 0 : m_mode < 2 && m_stack->currentWidget() == m_calc ? m_calc->mapTo(m_center, QPoint(0, 0)).y() + 118 : 0;
    m_side->setGeometry(beside ? w - side : 0, top, beside ? side : w, h - top);
    if (m_welcome) { m_welcome->setGeometry(m_center->rect()); m_welcome->raise(); }
}

void Window::resizeEvent(QResizeEvent *e)
{
    QMainWindow::resizeEvent(e);
    m_edges->place();
    cutCorners();
    fitMode();
    QMetaObject::invokeMethod(this, &Window::placePanel, Qt::QueuedConnection);
    placePanel();
}
void Window::closeEvent(QCloseEvent *e)
{
    if (!isMaximized() && !isFullScreen()) App::get().settings->setValue("size", size());
    e->accept();
}
void Window::changeEvent(QEvent *e)
{
    QMainWindow::changeEvent(e);
    if (e->type() == QEvent::WindowStateChange) placeFrame();
}
// A thin line around the window, and nothing to resize when it fills the screen.
void Window::placeFrame()
{
    const bool whole = isMaximized() || isFullScreen();
    const int line = whole ? 0 : 1;
    setContentsMargins(line, line, line, line);
    m_edges->setVisible(!whole);
    cutCorners();
    m_bar->retranslate();
}
// On X11 without a compositor nothing is transparent and the corners would be
// black: there the window is given their shape too.
void Window::cutCorners()
{
    if (QGuiApplication::platformName() != u"xcb") return;
    if (isMaximized() || isFullScreen()) return clearMask();
    QRegion shape(rect());
    for (int y = 0; y < Round; ++y) {
        const double up = Round - y - 0.5;
        const int in = qRound(Round - std::sqrt(Round * Round - up * up));
        for (int x : {0, width() - in}) for (int row : {y, height() - 1 - y}) shape -= QRect(x, row, in, 1);
    }
    setMask(shape);
}
void Window::paintEvent(QPaintEvent *)
{
    QPainter(this).fillRect(rect(), look().window);
}

// ---- settings ---------------------------------------------------------------------------------

void Window::showSettings()
{
    if (m_panel >= 0) openPanel(-1);
    if (!m_settings) {
        auto *scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setFocusPolicy(Qt::NoFocus);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto *body = new QWidget;
        scroll->setWidget(body);
        scroll->viewport()->setAutoFillBackground(false);
        body->setAutoFillBackground(false);
        auto *v = new QVBoxLayout(body);
        v->setContentsMargins(14, 6, 14, 14);
        v->setSpacing(8);
        auto *head = new QHBoxLayout;
        auto *title = new QLabel(T("Settings"));
        title->setStyleSheet("font-size:20px;font-weight:600");
        auto *done = new QPushButton(T("Done"));
        connect(done, &QPushButton::clicked, this, [this] { setMode(m_mode); });
        head->addWidget(title);
        head->addStretch(1);
        head->addWidget(done);
        v->addLayout(head);
        auto section = [v](const char *t) {
            v->addSpacing(8);
            auto *l = new QLabel(T(t));
            l->setStyleSheet("font-weight:600");
            v->addWidget(l);
        };
        auto row = [v](const char *t, QWidget *w) {
            auto *h = new QHBoxLayout;
            auto *l = new QLabel(T(t));
            l->setWordWrap(true);
            l->setBuddy(w);
            h->addWidget(l, 4);
            h->addWidget(w, 5);
            v->addLayout(h);
        };
        auto check = [this, v](const char *t, const char *key, bool on) {
            auto *c = new QCheckBox(T(t));
            c->setChecked(App::get().settings->value(key, on).toBool());
            connect(c, &QCheckBox::toggled, this, [key](bool b) { App::get().settings->setValue(key, b); App::get().reload(); });
            v->addWidget(c);
            return c;
        };
        section("Appearance");
        v->addWidget(lookCards(this));
        row("Theme", setting("theme", "system", themeOptions, "Theme", this));
        row("Language", languageSetting(this));
        section("Numbers");
        row("Separators", setting("numbers", "system", numberOptions, "Separators", this));
        check("Separate thousands", "grouping", true);
        row("Digits shown", setting("digits", "14", {{"6", "6"}, {"10", "10"}, {"14", "14"}, {"20", "20"}, {"30", "30"}, {"50", "50"}}, "Digits shown", this, false));
        row("Notation", setting("notation", "0", {{"Automatic", "0"}, {"Scientific", "1"}, {"Engineering", "2"}}, "Notation", this));
        section("Privacy");
        connect(check("Keep the history when closing", "keepHistory", true), &QCheckBox::toggled, m_history, &History::keep);
        check("Tell me when there is a new version", "updates", true);
        auto *n = new QLabel(T("Kalky only uses the internet for exchange rates and to look for new versions."));
        n->setWordWrap(true);
        n->setForegroundRole(QPalette::PlaceholderText);
        v->addWidget(n);
        v->addStretch(1);
        m_settings = scroll;
        m_stack->addWidget(scroll);
    }
    m_stack->setCurrentWidget(m_settings);
    if (auto *b = m_settings->findChild<QPushButton *>()) b->setFocus();
}

// ---- welcome -----------------------------------------------------------------------------------

void Window::welcome()
{
    delete m_welcome;
    auto chrome = [this](bool shown) { // until it starts, the bar only says the name
        for (QWidget *w : {m_modeButton, m_historyButton, m_menuButton}) w->setVisible(shown);
        m_bar->title = shown ? QString() : QStringLiteral("Kalky");
        m_bar->update();
    };
    chrome(false);
    auto *scroll = new QScrollArea(m_center);
    scroll->setWidgetResizable(true);
    scroll->setAutoFillBackground(true);
    scroll->viewport()->setAutoFillBackground(true);
    scroll->setStyleSheet("QScrollArea{background:palette(window)}");
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_welcome = scroll;
    auto *body = new QWidget;
    scroll->setWidget(body);
    auto *outer = new QHBoxLayout(body);
    outer->setContentsMargins(18, 16, 18, 16);
    auto *column = new QWidget;
    column->setMaximumWidth(520);
    outer->addWidget(column);
    auto *v = new QVBoxLayout(column);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(10);
    v->addStretch(1);
    // The first thing it says is a sum that many programs get wrong.
    auto *sum = new QLabel(firstSum());
    sum->setStyleSheet("font-size:32px;font-weight:300");
    v->addWidget(sum);
    auto *text = new QLabel(T("Exactly. Kalky starts simple; statistics, conversions, graphs and the rest are in the menu at the top left."));
    text->setWordWrap(true);
    v->addWidget(text);
    v->addSpacing(6);
    v->addWidget(lookCards(this));
    auto row = [v](const char *t, QWidget *w) {
        auto *h = new QHBoxLayout;
        auto *l = new QLabel(T(t));
        l->setBuddy(w);
        h->addWidget(l, 4);
        h->addWidget(w, 6);
        v->addLayout(h);
    };
    row("Theme", setting("theme", "system", themeOptions, "Theme", this));
    row("Language", languageSetting(this));
    row("Numbers", setting("numbers", "system", numberOptions, "Numbers", this));
    auto *start = combo({T(modes()[0].name), T(modes()[1].name)}, T("Start with"));
    start->setCurrentIndex(m_mode == 1);
    connect(start, &QComboBox::currentIndexChanged, this, [this](int i) { setMode(i); if (m_welcome) m_welcome->raise(); });
    row("Start with", start);
    v->addSpacing(6);
    auto *go = new QPushButton(T("Start calculating"));
    go->setDefault(true);
    go->setMinimumHeight(40);
    connect(go, &QPushButton::clicked, this, [this, chrome] {
        chrome(true);
        App::get().settings->setValue("welcomed", true);
        m_welcome->hide();
        m_welcome->deleteLater();
        m_welcome = nullptr;
        page()->activate();
    });
    connect(&App::get(), &App::formatChanged, sum, [sum] { sum->setText(firstSum()); });
    // A new language: the same page again, in its words.
    connect(&App::get(), &App::languageChanged, scroll, [this] { QMetaObject::invokeMethod(this, &Window::welcome, Qt::QueuedConnection); });
    v->addWidget(go);
    v->addStretch(1);
    m_welcome->setGeometry(m_center->rect());
    m_welcome->show();
    m_welcome->raise();
    go->setFocus();
}

// ---- updates --------------------------------------------------------------------------------------

void Window::checkUpdates()
{
    QSettings *s = App::get().settings;
    if (!s->value("welcomed").toBool() || !s->value("updates", true).toBool()) return;
    auto show = [this, s](const QString &version) {
        const QVersionNumber v = QVersionNumber::fromString(version);
        if (v.isNull() || v <= QVersionNumber::fromString(QStringLiteral(KALKY_VERSION)) || s->value("skipped").toString() == version || m_notice) return;
        m_notice = new QWidget;
        auto *h = new QHBoxLayout(m_notice);
        h->setContentsMargins(14, 4, 8, 6);
        auto *l = new QLabel(QStringLiteral("%1 <a href=\"https://github.com/Amariless/Kalky/releases/latest\">%2</a>").arg(T("Kalky %1 is available.").arg(v.toString()), T("Download")));
        l->setOpenExternalLinks(true);
        l->setWordWrap(true);
        auto *x = new QToolButton;
        x->setIcon(icon("close", look().text));
        x->setAccessibleName(T("Close"));
        connect(x, &QToolButton::clicked, this, [this, s, version] { s->setValue("skipped", version); m_notice->deleteLater(); m_notice = nullptr; });
        h->addWidget(l, 1);
        h->addWidget(x);
        static_cast<QVBoxLayout *>(m_center->layout())->addWidget(m_notice);
    };
    const QDateTime now = QDateTime::currentDateTimeUtc(), last = s->value("checked").toDateTime();
    if (last.isValid() && last.secsTo(now) < 24 * 3600 && last <= now) { show(s->value("latest").toString()); return; }
    auto *net = new QNetworkAccessManager(this);
    QNetworkRequest r(QUrl(QStringLiteral("https://api.github.com/repos/Amariless/Kalky/releases/latest")));
    r.setTransferTimeout(15000);
    r.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Kalky"));
    QNetworkReply *reply = net->get(r);
    connect(reply, &QNetworkReply::finished, this, [=] {
        net->deleteLater();
        if (reply->error() != QNetworkReply::NoError) return;
        s->setValue("checked", now);
        QString tag = QJsonDocument::fromJson(reply->read(1 << 20)).object()["tag_name"].toString();
        if (tag.startsWith(u'v')) tag.remove(0, 1);
        static const QRegularExpression ok(QStringLiteral("^\\d+\\.\\d+\\.\\d+$"));
        if (!ok.match(tag).hasMatch()) return;
        s->setValue("latest", tag);
        show(tag);
    });
}
