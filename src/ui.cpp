#include "ui.h"
#include "desktopcolors.h"

#include <QtWidgets>

using namespace calc;

// ---- language -----------------------------------------------------------------

static const char *const Languages[] = {"en", "es", "pt", "fr", "de", "it"};
static QHash<QByteArray, QString> g_texts;
static int g_language = 0;

QStringList languages()
{
    QStringList l;
    for (const char *s : Languages) l << QString::fromLatin1(s);
    return l;
}
int languageIndex() { return g_language; }
QString resolvedLanguage() { return QString::fromLatin1(Languages[g_language]); }

// The interface language, which may differ from the number format.
QString systemLanguage()
{
    for (const QString &l : QLocale::system().uiLanguages())
        if (languages().contains(l.left(2))) return l.left(2);
    return QStringLiteral("en");
}

static void loadLanguage(int language)
{
    g_language = language;
    g_texts.clear();
    if (!g_language) return;
    QFile f(QStringLiteral(":/i18n.tsv"));
    if (!f.open(QIODevice::ReadOnly)) return;
    for (const QByteArray &line : f.readAll().split('\n')) {
        const QList<QByteArray> c = line.split('\t');
        if (c.size() > g_language) g_texts.insert(c[0], QString::fromUtf8(c[g_language]));
    }
}

QString T(const char *english)
{
    const auto it = g_texts.constFind(QByteArray::fromRawData(english, qsizetype(strlen(english))));
    return it == g_texts.constEnd() ? QString::fromUtf8(english) : *it;
}

// ---- colours and looks -----------------------------------------------------------

static Look g_look;
const Look &look() { return g_look; }

static qreal luminance(const QColor &c)
{
    auto f = [](qreal v) { return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
    return 0.2126 * f(c.redF()) + 0.7152 * f(c.greenF()) + 0.0722 * f(c.blueF());
}
static qreal contrast(const QColor &a, const QColor &b)
{
    const qreal x = luminance(a), y = luminance(b);
    return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
}
static QColor mix(const QColor &a, const QColor &b, qreal t)
{
    return QColor::fromRgbF(float(a.redF() + (b.redF() - a.redF()) * t), float(a.greenF() + (b.greenF() - a.greenF()) * t),
                            float(a.blueF() + (b.blueF() - a.blueF()) * t));
}
// Moves c towards black or white until it can be read on bg.
static QColor readable(QColor c, const QColor &bg, qreal want = 4.5)
{
    const QColor to = luminance(bg) > 0.18 ? Qt::black : Qt::white;
    for (int i = 0; i < 20 && contrast(c, bg) < want; ++i) c = mix(c, to, 0.12);
    return c;
}

static bool systemIsDark()
{
    const desktop::Colors c = desktop::read();
    if (c.source.startsWith(u"KDE") && c.window.isValid()) return luminance(c.window) < 0.18;
    if (desktop::portalScheme()) return desktop::portalScheme() == 1;
    if (c.window.isValid()) return luminance(c.window) < 0.18;
    static const bool start = luminance(QGuiApplication::palette().color(QPalette::Window)) < 0.18;
    return start;
}

QString lookName(Look::Kind k)
{
    switch (k) {
    case Look::Desk: return T("Desk 70s");
    case Look::Pocket: return T("Pocket 80s");
    case Look::Fluorescent: return T("Fluorescent");
    default: return T("Native");
    }
}

Look makeLook(Look::Kind kind, const QString &theme)
{
    Look l;
    l.kind = kind;
    l.theme = theme;
    l.dark = theme == u"dark" || (theme != u"light" && systemIsDark());
    if (l.dark) {
        l.window = 0x1D1F23; l.display = 0x16181B; l.key = 0x2C2F35; l.op = 0x24272C; l.text = 0xECEEF1;
        l.dim = 0xA2A9B5; l.accent = 0x6CC3AB; l.error = 0xFF9A8F;
    } else {
        l.window = 0xF3F4F6; l.display = 0xFCFCFD; l.key = 0xFFFFFF; l.op = 0xE6E8EC; l.text = 0x1B1D21;
        l.dim = 0x5A606B; l.accent = 0x1F6F5C; l.error = 0xB3261E;
    }
    if (theme == u"desktop") {
        const desktop::Colors c = desktop::read();
        if (c.window.isValid()) {
            l.dark = luminance(c.window) < 0.18;
            l.window = c.window;
            l.text = readable(c.windowText.isValid() ? c.windowText : l.text, l.window, 7);
            l.display = c.view.isValid() ? c.view : mix(l.window, Qt::white, l.dark ? 0.03 : 0.5);
            l.key = c.button.isValid() && c.button != l.window ? c.button : mix(l.window, Qt::white, l.dark ? 0.09 : 0.6);
            l.op = mix(l.window, l.text, 0.06);
            l.dim = readable(mix(l.text, l.window, 0.3), l.window);
        }
        if (c.accent.isValid()) l.accent = c.accent;
    }
    l.onDisplay = readable(l.text, l.display, 7);
    l.dimDisplay = readable(l.dim, l.display);
    l.error = readable(l.error, l.display);
    l.onKey = readable(l.text, l.key, 7);
    l.onOp = readable(l.text, l.op, 7);
    l.fn = mix(l.window, l.op, 0.45);
    l.onFn = readable(l.text, l.fn, 7);
    l.line = mix(l.window, l.text, 0.16);
    // Real objects have one colour each: the theme only chooses the forms around them.
    switch (kind) {
    case Look::Native: break;
    case Look::Desk:
        l.dark = true;
        l.window = 0x1B1A19; l.text = 0xF2EFEA; l.dim = 0xB4AEA5; l.display = 0x26281F; l.onDisplay = 0xE4E9CF;
        l.dimDisplay = 0xA6AD8E; l.error = 0xFFA48C; l.key = 0x111110; l.onKey = 0xF7F5F1; l.op = 0x54382B; l.onOp = 0xFBF3EC;
        l.fn = 0x33312E; l.onFn = 0xEFEBE4; l.accent = 0xE3B53C; l.line = 0x3B3936;
        break;
    case Look::Pocket:
        l.dark = true;
        l.window = 0x39434F; l.text = 0xF1F4F7; l.dim = 0xC3CCD6; l.display = 0xB4BFA8; l.onDisplay = 0x1A2118;
        l.dimDisplay = 0x404A39; l.error = 0x7A1410; l.key = 0xD9DDE0; l.onKey = 0x15191E; l.op = 0x232A33; l.onOp = 0xF1F4F7;
        l.fn = 0x2C343E; l.onFn = 0xE8EDF2; l.accent = 0xD9774A; l.line = 0x56616E;
        break;
    case Look::Fluorescent:
        l.dark = false;
        l.window = 0xE4DDCC; l.text = 0x2A261E; l.dim = 0x5F5747; l.display = 0x0C1514; l.onDisplay = 0x7CF3DC;
        l.dimDisplay = 0x4FA897; l.error = 0xFFB08A; l.key = 0xFAF6EC; l.onKey = 0x2A261E; l.op = 0xC9BFA8; l.onOp = 0x2A261E;
        l.fn = 0x5A5447; l.onFn = 0xF8F3E7; l.accent = 0xD8602A; l.line = 0xBDB39C;
        break;
    }
    l.onAccent = contrast(l.accent, QColor(0x121212)) > contrast(l.accent, Qt::white) ? QColor(0x121212) : QColor(Qt::white);
    if (contrast(l.accent, l.onAccent) < 4.5) l.accent = readable(l.accent, l.onAccent);
    return l;
}

static void applyLook(const Look &l)
{
    g_look = l;
    QPalette p;
    const QColor field = l.kind == Look::Native ? l.display : mix(l.window, l.dark ? Qt::black : Qt::white, l.dark ? 0.3 : 0.55);
    const QColor button = l.kind == Look::Native ? l.key : mix(l.window, l.text, 0.1);
    p.setColor(QPalette::Window, l.window);
    p.setColor(QPalette::WindowText, l.text);
    p.setColor(QPalette::Base, field);
    p.setColor(QPalette::AlternateBase, mix(field, l.text, 0.04));
    p.setColor(QPalette::Text, readable(l.text, field, 7));
    p.setColor(QPalette::Button, button);
    p.setColor(QPalette::ButtonText, readable(l.text, button, 7));
    p.setColor(QPalette::PlaceholderText, readable(mix(l.text, field, 0.35), field));
    p.setColor(QPalette::Highlight, l.accent);
    p.setColor(QPalette::HighlightedText, l.onAccent);
    p.setColor(QPalette::Link, readable(l.accent, l.window));
    p.setColor(QPalette::ToolTipBase, field);
    p.setColor(QPalette::ToolTipText, readable(l.text, field, 7));
    for (auto r : {QPalette::Text, QPalette::ButtonText, QPalette::WindowText})
        p.setColor(QPalette::Disabled, r, mix(l.text, l.window, 0.5));
    QApplication::setPalette(p);
    const QString line = l.line.name(), acc = readable(l.accent, l.window, 3).name();
    const QString over = mix(l.window, l.text, 0.09).name();
    qApp->setStyleSheet(QStringLiteral(
        "QLineEdit,QComboBox,QSpinBox,QDateEdit,QPlainTextEdit{border:1px solid %1;border-radius:6px;padding:5px 8px;background:palette(base);color:palette(text);"
        "selection-background-color:%3;selection-color:%4}"
        "QLineEdit:focus,QComboBox:focus,QSpinBox:focus,QDateEdit:focus,QPlainTextEdit:focus{border:2px solid %2;padding:4px 7px}"
        "QComboBox::drop-down,QDateEdit::drop-down{border:0;width:22px}"
        "QComboBox QAbstractItemView{background:palette(base);border:1px solid %1;selection-background-color:%3;selection-color:%4;padding:2px}"
        "QPushButton,QToolButton{border:1px solid transparent;border-radius:6px;padding:6px 10px;background:transparent}"
        "QPushButton{background:palette(button);border-color:%1}"
        "QPushButton:hover,QToolButton:hover{background:%5}QPushButton:pressed,QToolButton:pressed{background:%1}"
        "QPushButton:focus,QToolButton:focus{border:2px solid %2;padding:5px 9px}"
        "QPushButton:default{background:%3;color:%4;border-color:%3}"
        "QToolButton:checked{background:%5;font-weight:600}QToolButton::menu-indicator{image:none}"
        "QListWidget,QTableWidget{border:0;background:transparent;outline:0}"
        "QMenu{background:palette(base);color:palette(text);border:1px solid %1;padding:4px}"
        "QMenu::item{padding:6px 22px 6px 12px;border-radius:4px}QMenu::item:selected{background:%3;color:%4}"
        "QMenu::separator{height:1px;background:%1;margin:4px 8px}QMenu::icon{padding-left:8px}"
        "QScrollBar:vertical{width:10px;background:transparent;margin:0}QScrollBar::handle:vertical{background:%1;border-radius:4px;min-height:28px;margin:1px}"
        "QScrollBar::add-line,QScrollBar::sub-line{height:0;width:0}QScrollBar::add-page,QScrollBar::sub-page{background:transparent}"
        "QScrollArea{border:0;background:transparent}").arg(line, acc, l.accent.name(), l.onAccent.name(), over));
}

// ---- app -----------------------------------------------------------------------------

App &App::get()
{
    static App *a = new App;
    return *a;
}

App::App()
    : settings(new QSettings(QSettings::IniFormat, QSettings::UserScope, "kalky", "kalky", this))
    , m_worker(new QObject)
{
    m_worker->moveToThread(&m_thread);
    m_thread.setStackSize(16 * 1024 * 1024); // deep expressions recurse
    m_thread.start(QThread::LowPriority);
}

void App::stop()
{
    calc::abort();
    m_thread.quit();
    if (!m_thread.wait(300)) { // a long calculation: nobody is waiting for it now
        settings->sync();
        std::_Exit(0);
    }
}

quint64 App::cancel(QObject *context)
{
    QMutexLocker l(&m_lock);
    m_newest[context] = ++m_count;
    if (m_running == context) calc::abort();
    return m_count;
}
bool App::begin(QObject *context, quint64 id)
{
    QMutexLocker l(&m_lock);
    if (m_newest.value(context) != id) return false;
    m_running = context;
    calc::allow();
    return true;
}
void App::end()
{
    QMutexLocker l(&m_lock);
    m_running = nullptr;
    m_idle.wakeAll();
}
void App::quiet()
{
    QMutexLocker l(&m_lock);
    for (quint64 &id : m_newest) id = ++m_count;
    if (m_running) calc::abort();
    while (m_running) m_idle.wait(&m_lock);
}

void App::reload()
{
    QString code = settings->value("language").toString();
    if (code.isEmpty()) code = systemLanguage();
    const int language = std::max(0, int(languages().indexOf(code)));
    const QLocale loc = QLocale::system();
    const QString numbers = settings->value("numbers", "system").toString();
    QString dec = loc.decimalPoint(), group = loc.groupSeparator();
    if (numbers == u"point") { dec = u'.'; group = u','; }
    else if (numbers == u"comma") { dec = u','; group = u'.'; }
    else if (numbers == u"space") { group = QChar(0x202f); }
    Format f;
    f.decimal = dec == u"," ? u',' : u'.';
    if (group.isEmpty() || group == QString(f.decimal)) group = QChar(0x202f);
    f.group = settings->value("grouping", true).toBool() ? group : QString();
    f.digits = std::clamp(settings->value("digits", 14).toInt(), 4, 50);
    f.notation = Format::Notation(std::clamp(settings->value("notation", 0).toInt(), 0, 2));
    angle = Angle(std::clamp(settings->value("angle", 0).toInt(), 0, 2));
    const Look l = makeLook(Look::Kind(std::clamp(settings->value("look", 0).toInt(), 0, 3)), settings->value("theme", "system").toString());

    const bool newLanguage = language != g_language, newFormat = newLanguage || f != format, newLook = l != g_look;
    if (newFormat) {
        quiet();
        format = f;
        if (newLanguage) loadLanguage(language);
    }
    if (newLook) { applyLook(l); Q_EMIT lookChanged(); }
    if (newLanguage) Q_EMIT languageChanged();
    if (newFormat) Q_EMIT formatChanged();
}

void App::setAngle(Angle a)
{
    angle = a;
    settings->setValue("angle", int(a));
    Q_EMIT angleChanged();
}

QString errorText(Err e, const QString &what)
{
    switch (e) {
    case Err::None:
    case Err::Empty: return {};
    case Err::Syntax: return T("Something is missing or misplaced");
    case Err::Paren: return what.isEmpty() ? T("There is a ) without its (") : T("Write %1 with parentheses").arg(what + QStringLiteral("( )"));
    case Err::Unknown: return T("I don't know “%1”").arg(what);
    case Err::Args: return T("%1 needs other values").arg(what + QStringLiteral("( )"));
    case Err::DivZero: return T("Cannot divide by zero");
    case Err::Domain: return T("Not defined for that value");
    case Err::TooBig: return T("Too large to calculate");
    case Err::Timeout: return T("It takes too long");
    case Err::NoResult: return T("I cannot calculate this");
    }
    return {};
}

bool reducedMotion()
{
    return !QApplication::style()->styleHint(QStyle::SH_Widget_Animation_Duration) || qEnvironmentVariableIsSet("KALKY_NO_MOTION");
}

// Line icons on a 24-unit grid, one weight. M/L points, C curves, O circle, Z close.
QIcon icon(const QString &name, const QColor &c)
{
    static const QHash<QString, const char *> paths{
        {"basic", "M 5 3 L 19 3 L 19 21 L 5 21 Z M 8.5 7 L 15.5 7 M 8.5 12 L 8.6 12 M 12 12 L 12.1 12 M 15.5 12 L 15.6 12 M 8.5 16.5 L 8.6 16.5 M 12 16.5 L 12.1 16.5 M 15.5 16.5 L 15.6 16.5"},
        {"sci", "M 15 4 C 11 3 11.5 7 11 12 C 10.5 18 10 21 6.5 20 M 7.5 11 L 14.5 11 M 15 14 L 20 20 M 20 14 L 15 20"},
        {"stats", "M 4 20 L 20 20 M 6.5 20 L 6.5 13 M 12 20 L 12 5 M 17.5 20 L 17.5 10"},
        {"bases", "M 5 7 L 7 5.5 L 7 18.5 M 14 5.5 C 10.5 5.5 10.5 18.5 14 18.5 C 17.5 18.5 17.5 5.5 14 5.5"},
        {"convert", "M 4 8 L 19 8 M 15.5 4.5 L 19 8 L 15.5 11.5 M 20 16 L 5 16 M 8.5 12.5 L 5 16 L 8.5 19.5"},
        {"graph", "M 4 4 L 4 20 L 20 20 M 6.5 16 C 10 16 10 6 13 6 C 16 6 15.5 13 20 13"},
        {"equation", "M 4 6 L 10 12 M 10 6 L 4 12 M 13.5 7.5 L 20 7.5 M 13.5 11.5 L 20 11.5 M 4 18 L 20 18"},
        {"matrix", "M 7.5 4 L 4.5 4 L 4.5 20 L 7.5 20 M 16.5 4 L 19.5 4 L 19.5 20 L 16.5 20 M 9.5 9 L 9.6 9 M 14.5 9 L 14.6 9 M 9.5 15 L 9.6 15 M 14.5 15 L 14.6 15"},
        {"money", "M 3 6.5 L 21 6.5 L 21 17.5 L 3 17.5 Z O 12 12 2.6 M 6.2 12 L 6.3 12 M 17.7 12 L 17.8 12"},
        {"dates", "M 4 6 L 20 6 L 20 20 L 4 20 Z M 4 10.5 L 20 10.5 M 8.5 3.5 L 8.5 7.5 M 15.5 3.5 L 15.5 7.5"},
        {"history", "O 12 12 8.5 M 12 7 L 12 12 L 15.5 14"},
        {"menu", "M 4 7 L 20 7 M 4 12 L 20 12 M 4 17 L 20 17"},
        {"down", "M 7 10 L 12 15 L 17 10"},
        {"back", "M 9 5.5 L 20.5 5.5 L 20.5 18.5 L 9 18.5 L 3 12 Z M 11.5 9 L 17 15 M 17 9 L 11.5 15"},
        {"swap", "M 8 4 L 8 20 M 4.5 16.5 L 8 20 L 11.5 16.5 M 16 20 L 16 4 M 12.5 7.5 L 16 4 L 19.5 7.5"},
        {"close", "M 6 6 L 18 18 M 18 6 L 6 18"},
        {"plus", "M 12 5 L 12 19 M 5 12 L 19 12"},
        {"maximize", "M 6 6 L 18 6 L 18 18 L 6 18 Z"},
        {"restore", "M 5 9 L 15 9 L 15 19 L 5 19 Z M 9 9 L 9 5 L 19 5 L 19 15 L 15 15"},
        {"minus", "M 5 12 L 19 12"},
        {"home", "M 12 3 L 12 7 M 12 17 L 12 21 M 3 12 L 7 12 M 17 12 L 21 12 O 12 12 5"},
        {"functions", "M 5 18.5 C 8.5 18.5 7.5 5.5 11 5.5 M 5.5 11 L 11 11 M 15 6.5 L 20 6.5 M 15 12 L 20 12 M 15 17.5 L 20 17.5"}};
    QIcon ic;
    for (int px : {18, 27, 36}) {
        QPixmap pm(px, px);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(px / 24.0, px / 24.0);
        QPainterPath path;
        const QStringList t = QString::fromLatin1(paths.value(name, "")).split(u' ', Qt::SkipEmptyParts);
        auto n = [&](int i) { return t[i].toDouble(); };
        for (int i = 0; i < t.size();) {
            if (t[i] == u"M") { path.moveTo(n(i + 1), n(i + 2)); i += 3; }
            else if (t[i] == u"L") { path.lineTo(n(i + 1), n(i + 2)); i += 3; }
            else if (t[i] == u"C") { path.cubicTo(n(i + 1), n(i + 2), n(i + 3), n(i + 4), n(i + 5), n(i + 6)); i += 7; }
            else if (t[i] == u"O") { path.addEllipse(QPointF(n(i + 1), n(i + 2)), n(i + 3), n(i + 3)); i += 4; }
            else { path.closeSubpath(); ++i; }
        }
        p.setPen(QPen(c, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPath(path);
        p.end();
        ic.addPixmap(pm);
    }
    return ic;
}

// ---- number entry -----------------------------------------------------------------------

QPointer<NumEdit> NumEdit::last;

NumEdit::NumEdit(QWidget *parent) : QLineEdit(parent)
{
    setMaxLength(20000);
    connect(&App::get(), &App::formatChanged, this, [this, was = App::get().decimal()]() mutable {
        const QChar now = App::get().decimal();
        if (now != was && !raw) {
            const QSignalBlocker b(this); // it still says the same
            const int at = cursorPosition();
            setText(relocalize(text(), was, now));
            setCursorPosition(at);
        }
        was = now;
    });
}

void NumEdit::type(const QString &s)
{
    insert(s);
}

void NumEdit::focusInEvent(QFocusEvent *e)
{
    last = this;
    QLineEdit::focusInEvent(e);
}

void NumEdit::pasteClean()
{
    const QString t = QGuiApplication::clipboard()->text();
    insert(raw ? t.simplified() : cleanPaste(t.left(maxLength()), App::get().decimal()));
}

void NumEdit::keyPressEvent(QKeyEvent *e)
{
    if (e->matches(QKeySequence::Paste)) { pasteClean(); return; }
    const QString t = e->text();
    if (!raw && !(e->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) && t.size() == 1) {
        const QChar c = t[0], dec = App::get().decimal();
        // The keypad's decimal key follows the keyboard layout, not the region.
        if (c == u'.' || (c == u',' && (dec == u',' || (e->modifiers() & Qt::KeypadModifier)))) { insert(dec); return; }
        if (c == u'*') { insert(QStringLiteral("×")); return; }
        if (c == u'/' || c == u':') { insert(QStringLiteral("÷")); return; }
        if (c == u'-') { insert(QStringLiteral("−")); return; }
    }
    QLineEdit::keyPressEvent(e);
}

void NumEdit::contextMenuEvent(QContextMenuEvent *e)
{
    QMenu m;
    auto add = [&](const QString &text, QKeySequence::StandardKey k, auto what) { // this order of arguments: Qt 6.2 has no other
        QAction *a = m.addAction(text, this, what);
        a->setShortcut(k);
        return a;
    };
    add(T("Cut"), QKeySequence::Cut, &QLineEdit::cut)->setEnabled(hasSelectedText());
    add(T("Copy"), QKeySequence::Copy, &QLineEdit::copy)->setEnabled(hasSelectedText());
    add(T("Paste"), QKeySequence::Paste, &NumEdit::pasteClean);
    m.addSeparator();
    add(T("Select all"), QKeySequence::SelectAll, &QLineEdit::selectAll);
    m.exec(e->globalPos());
}

// ---- keys ----------------------------------------------------------------------------------

Key::Key(const QString &label, Role r, QWidget *parent) : QAbstractButton(parent), role(r)
{
    setText(label);
    setAccessibleName(label);
    setFocusPolicy(Qt::TabFocus); // a click leaves the cursor in the entry
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setAttribute(Qt::WA_Hover);
}

void Key::flash()
{
    m_flash = true;
    update();
    QTimer::singleShot(90, this, [this] { m_flash = false; update(); });
}

void Key::paintKey(QPainter &p, QRectF r, const Look &l, Role role, const QString &label, const QFont &font,
                   bool down, bool hover, bool focus, bool checked)
{
    p.setRenderHint(QPainter::Antialiasing);
    QColor bg = role == Digit ? l.key : role == Equals ? l.accent : role == Function ? l.fn : l.op;
    QColor fg = role == Digit ? l.onKey : role == Equals ? l.onAccent : role == Function ? l.onFn : l.onOp;
    if (l.kind == Look::Desk && role == Clear) { bg = 0x9E2B22; fg = Qt::white; }
    if (checked) { bg = mix(bg, l.accent, 0.35); fg = readable(fg, bg, 4.5); }
    const QColor lift = luminance(bg) > 0.4 ? Qt::black : Qt::white;
    if (hover && !down) bg = mix(bg, lift, 0.06);
    QPainterPath shape;
    p.setPen(Qt::NoPen);
    switch (l.kind) {
    case Look::Native: {
        r.adjust(1, 1, -1, -1);
        if (down) bg = mix(bg, lift, 0.14);
        shape.addRoundedRect(r, 5, 5);
        p.fillPath(shape, bg);
        if (!l.dark && role == Digit) { p.setPen(QPen(l.line, 1)); p.drawPath(shape); }
        break;
    }
    case Look::Desk: { // convex discs; small keys are pills
        r.adjust(2, 2, -2, -3);
        const qreal d = std::min(r.width(), r.height());
        QRectF k = role == Function ? QRectF(r.center().x() - std::min(r.width(), d * 1.5) / 2, r.center().y() - d / 2, std::min(r.width(), d * 1.5), d)
                                    : QRectF(r.center().x() - d / 2, r.center().y() - d / 2, d, d);
        if (label.size() > 3) k = QRectF(r.x(), k.y(), r.width(), k.height());
        p.setBrush(QColor(0, 0, 0, 150));
        p.drawRoundedRect(k.translated(0, down ? 0.5 : 2), d / 2, d / 2);
        if (down) k.translate(0, 1);
        QRadialGradient g(k.center() - QPointF(k.width() * 0.16, k.height() * 0.24), k.width() * 0.75);
        g.setColorAt(0, mix(bg, Qt::white, down ? 0.1 : 0.24));
        g.setColorAt(0.55, mix(bg, Qt::white, 0.04));
        g.setColorAt(1, mix(bg, Qt::black, 0.3));
        shape.addRoundedRect(k, d / 2, d / 2);
        p.fillPath(shape, g);
        r = k;
        break;
    }
    case Look::Pocket: { // moulded plastic
        r.adjust(2, 2, -2, -4);
        p.setBrush(QColor(0, 0, 0, 110));
        p.drawRoundedRect(r.adjusted(-1, 0, 1, down ? 1 : 3), 4, 4);
        if (down) r.translate(0, 1.5);
        QLinearGradient g(r.topLeft(), r.bottomLeft());
        g.setColorAt(0, mix(bg, Qt::white, down ? 0 : 0.22));
        g.setColorAt(0.18, bg);
        g.setColorAt(1, mix(bg, Qt::black, 0.16));
        shape.addRoundedRect(r, 3, 3);
        p.fillPath(shape, g);
        break;
    }
    case Look::Fluorescent: { // tall caps with a sloped front
        r.adjust(1.5, 1.5, -1.5, -1.5);
        shape.addRoundedRect(r, 3, 3);
        p.fillPath(shape, mix(bg, Qt::black, 0.28));
        const qreal front = std::min(6.0, r.height() * 0.16);
        r.adjust(1.5, down ? 2 : 0.5, -1.5, down ? -1.5 : -front);
        QPainterPath top;
        top.addRoundedRect(r, 3, 3);
        QLinearGradient g(r.topLeft(), r.bottomLeft());
        g.setColorAt(0, mix(bg, Qt::white, 0.18));
        g.setColorAt(1, bg);
        p.fillPath(top, g);
        break;
    }
    }
    if (focus) {
        p.setPen(QPen(role == Equals ? fg : readable(l.accent, bg, 3), 2));
        p.setBrush(Qt::NoBrush);
        const qreal rad = l.kind == Look::Desk ? r.height() / 2 - 2 : 4;
        p.drawRoundedRect(r.adjusted(2, 2, -2, -2), rad, rad);
    }
    if (label == u"⌫") {
        const int s = int(font.pixelSize() * 1.15);
        ::icon("back", fg).paint(&p, QRectF(r.center() - QPointF(s, s) / 2.0, QSizeF(s, s)).toRect());
        return;
    }
    p.setPen(fg);
    QFont f = font;
    const qreal room = r.width() - (l.kind == Look::Desk ? 8 : 4), w = QFontMetricsF(f).horizontalAdvance(label);
    if (w > room) f.setPixelSize(std::max(8, int(f.pixelSize() * room / w)));
    p.setFont(f);
    p.drawText(r, Qt::AlignCenter, label);
}

void Key::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    QFont f = font();
    const qreal h = std::min(height() * 0.42, width() * 0.40);
    f.setPixelSize(int(std::clamp(h * scale, 11.0, 26.0)));
    if (role == Digit) f.setWeight(QFont::Medium);
    paintKey(p, rect(), look(), role, text(), f, isDown() || m_flash, underMouse() && isEnabled(), hasFocus(), isChecked());
}

// ---- results ----------------------------------------------------------------------------------

QString segmentFamily()
{
    static const QString family = [] {
        const int id = QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/DSEG14Classic-Regular.ttf"));
        return id < 0 ? QString() : QFontDatabase::applicationFontFamilies(id).value(0);
    }();
    return family;
}
QFont displayFont(const QString &text, qreal px)
{
    QFont f = QApplication::font();
    if ((look().kind == Look::Pocket || look().kind == Look::Fluorescent) && !segmentFamily().isEmpty()) {
        static const QRegularExpression ok(QStringLiteral("^[0-9A-Z.,+\\-/ ]*$"));
        if (ok.match(text).hasMatch()) { f = QFont(segmentFamily()); px *= 0.8; }
    }
    f.setPixelSize(std::max(9, int(px)));
    return f;
}

// What the segments can show: "1.5×10²³" is written 1.5E23.
static QString forSegments(QString t)
{
    if (look().kind != Look::Pocket && look().kind != Look::Fluorescent) return t;
    static const QString sup = QStringLiteral("⁰¹²³⁴⁵⁶⁷⁸⁹");
    static const QRegularExpression power(QStringLiteral("×10(⁻?)([⁰¹²³⁴⁵⁶⁷⁸⁹]+)"));
    const auto m = power.match(t);
    if (m.hasMatch()) {
        QString e = m.captured(2);
        for (QChar &c : e) c = QChar(u'0' + int(sup.indexOf(c)));
        t.replace(m.capturedStart(), m.capturedLength(), QStringLiteral("E") + (m.captured(1).isEmpty() ? "" : "-") + e);
    }
    t.replace(u'−', u'-');
    t.replace(QChar(0x202f), u' ');
    t.replace(QChar(0xa0), u' ');
    return t;
}

ResultLabel::ResultLabel(QWidget *parent) : QWidget(parent), m_noteTimer(new QTimer(this))
{
    setFocusPolicy(Qt::TabFocus);
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_noteTimer->setSingleShot(true);
    connect(m_noteTimer, &QTimer::timeout, this, [this] { m_note = m_savedNote; update(); });
}

void ResultLabel::set(const QString &text, const QString &copy, bool dim, bool error)
{
    m_text = text;
    m_copy = copy;
    m_dim = dim;
    m_error = error;
    setAccessibleName(text);
    setToolTip(copy.isEmpty() ? QString() : T("Click to copy"));
    update();
}

void ResultLabel::setValue(const Value &v, const Format &f, bool dim)
{
    if (v.ok()) set(calc::format(v, f), plain(v, f), dim);
    else set(errorText(v.err, v.what), {}, false, true);
}
void ResultLabel::setNote(const QString &t)
{
    m_savedNote = t;
    if (!m_noteTimer->isActive()) { m_note = t; update(); }
}

void ResultLabel::copy()
{
    if (m_copy.isEmpty()) return;
    QGuiApplication::clipboard()->setText(m_copy);
    m_note = T("Copied");
    m_noteTimer->start(1200);
    update();
}

void ResultLabel::rise()
{
    if (reducedMotion()) return;
    auto *a = new QVariantAnimation(this);
    a->setDuration(140);
    a->setStartValue(10.0);
    a->setEndValue(0.0);
    a->setEasingCurve(QEasingCurve::OutQuart);
    connect(a, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) { m_shift = v.toReal(); update(); });
    a->start(QAbstractAnimation::DeleteWhenStopped);
}

void ResultLabel::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    const Look &l = look();
    const QColor strong = plainStyle ? l.text : l.onDisplay, dim = plainStyle ? l.dim : l.dimDisplay;
    QRectF r = QRectF(rect()).adjusted(2, 0, -2, 0);
    if (!m_note.isEmpty()) {
        QFont f = font();
        f.setPixelSize(13);
        p.setFont(f);
        p.setPen(dim);
        p.drawText(r, Qt::AlignLeft | Qt::AlignVCenter, m_note);
        r.setLeft(r.left() + QFontMetricsF(f).horizontalAdvance(m_note) + 14);
    }
    p.translate(0, m_shift);
    const QString t = m_error ? m_text : forSegments(m_text);
    QFont f = m_error ? font() : displayFont(t, big);
    if (m_error) f.setPixelSize(17);
    const qreal w = QFontMetricsF(f).horizontalAdvance(t);
    const int least = m_error ? 12 : 17;
    if (w > r.width()) f.setPixelSize(std::max(least, int(f.pixelSize() * r.width() / w)));
    p.setFont(f);
    p.setPen(m_error ? (plainStyle ? readable(l.error, l.window) : l.error) : m_dim ? dim : strong);
    const QFontMetricsF fm(f);
    // Too long even so: the beginning matters most, and copying takes it all.
    p.drawText(r, Qt::AlignRight | Qt::AlignVCenter, fm.horizontalAdvance(t) > r.width() ? fm.elidedText(t, Qt::ElideRight, r.width()) : t);
    if (hasFocus()) {
        p.resetTransform();
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(dim, 1.5));
        p.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 5, 5);
    }
}

void ResultLabel::mouseReleaseEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton && rect().contains(e->pos())) copy();
}
void ResultLabel::keyPressEvent(QKeyEvent *e)
{
    if (e->matches(QKeySequence::Copy) || e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter || e->key() == Qt::Key_Space) copy();
    else QWidget::keyPressEvent(e);
}
void ResultLabel::contextMenuEvent(QContextMenuEvent *e)
{
    QMenu m;
    m.addAction(T("Copy"), this, &ResultLabel::copy)->setEnabled(!m_copy.isEmpty());
    if (!m_savedNote.isEmpty() && m_savedNote.contains(u'/'))
        m.addAction(T("Copy as a fraction"), this, [this] {
            QString f = m_savedNote;
            QGuiApplication::clipboard()->setText(f.remove(QStringLiteral("= ")));
        });
    m.exec(e->globalPos());
}

ResultRow::ResultRow(const QString &label, QWidget *parent) : QAbstractButton(parent), m_label(label)
{
    setFocusPolicy(Qt::TabFocus);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setAttribute(Qt::WA_Hover);
    connect(this, &QAbstractButton::clicked, this, [this] {
        if (m_copy.isEmpty()) return;
        QGuiApplication::clipboard()->setText(m_copy);
        m_copied = true;
        update();
        QTimer::singleShot(1200, this, [this] { m_copied = false; update(); });
    });
}
QSize ResultRow::sizeHint() const { return {240, strong ? 44 : 30}; }
void ResultRow::set(const QString &value, const QString &copy)
{
    m_value = value;
    m_copy = copy.isEmpty() ? value : copy;
    setAccessibleName(m_label + u' ' + value);
    setToolTip(value.isEmpty() ? QString() : T("Click to copy"));
    update();
}
void ResultRow::setValue(const Value &v)
{
    const Format &f = App::get().format;
    if (v.ok()) set(calc::format(v, f), plain(v, f));
    else { set(errorText(v.err, v.what)); m_copy.clear(); }
}
void ResultRow::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    const Look &l = look();
    p.setRenderHint(QPainter::Antialiasing);
    if (underMouse() && !m_copy.isEmpty()) {
        p.setPen(Qt::NoPen);
        p.setBrush(mix(l.window, l.text, 0.07));
        p.drawRoundedRect(rect(), 5, 5);
    }
    if (hasFocus()) {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(readable(l.accent, l.window, 3), 2));
        p.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 5, 5);
    }
    const QRect r = rect().adjusted(8, 0, -8, 0);
    QFont f = font();
    p.setFont(f);
    p.setPen(l.dim);
    const QString label = m_copied ? T("Copied") : m_label;
    const int lw = std::min(QFontMetrics(f).horizontalAdvance(label) + 6, r.width() * 6 / 10);
    p.drawText(QRect(r.x(), r.y(), lw, r.height()), Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics(f).elidedText(label, Qt::ElideRight, lw));
    const int room = r.width() - lw - 12;
    f.setPixelSize(strong ? 24 : 15);
    if (strong) f.setWeight(QFont::Medium);
    while (f.pixelSize() > 10 && QFontMetrics(f).horizontalAdvance(m_value) + 2 > room) f.setPixelSize(f.pixelSize() - 1);
    p.setFont(f);
    p.setPen(l.text);
    p.drawText(r, Qt::AlignRight | Qt::AlignVCenter, QFontMetrics(f).elidedText(m_value, Qt::ElideRight, room));
}

void drawArrow(QWidget *w)
{
    QPainter p(w);
    icon("down", w->isEnabled() ? look().dim : look().line).paint(&p, QRect(w->width() - 24, (w->height() - 18) / 2, 18, 18));
}

namespace {
class Combo : public QComboBox
{
protected:
    void paintEvent(QPaintEvent *e) override { QComboBox::paintEvent(e); drawArrow(this); }
    void wheelEvent(QWheelEvent *e) override { if (hasFocus()) QComboBox::wheelEvent(e); else e->ignore(); } // scroll the page, not the choice
};
}

QComboBox *combo(const QStringList &items, const QString &name)
{
    auto *c = new Combo;
    c->setFocusPolicy(Qt::StrongFocus);
    c->addItems(items);
    c->setAccessibleName(name);
    c->setMaxVisibleItems(14);
    c->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    c->setMinimumContentsLength(6);
    c->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    return c;
}
