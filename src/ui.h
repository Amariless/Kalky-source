// What every page shares: settings, number format, the worker that
// calculates, colours and looks, and the few widgets drawn by hand.
#pragma once
#include "engine.h"
#include <QAbstractButton>
#include <QComboBox>
#include <QLineEdit>
#include <QPointer>
#include <QSettings>
#include <QThread>
#include <QVBoxLayout>

QString T(const char *english); // the interface text in the chosen language
QStringList languages();        // "en", "es"…
int languageIndex();
QString resolvedLanguage();
QString systemLanguage();

struct Look {
    enum Kind { Native, Desk, Pocket, Fluorescent } kind = Native;
    bool dark = false;
    QColor window, display, text, dim;   // text and dim are read on window
    QColor onDisplay, dimDisplay, error; // read on display
    QColor key, onKey, op, onOp, fn, onFn, accent, onAccent, line;
};
const Look &look();
Look makeLook(Look::Kind kind, const QString &theme); // for the previews too
QString lookName(Look::Kind k);

class App : public QObject
{
    Q_OBJECT
public:
    static App &get();
    QSettings *settings;
    calc::Format format;
    calc::Angle angle = calc::Angle::Deg;
    QChar decimal() const { return format.decimal; }
    void reload();      // after changing a setting: language, numbers, colours
    void setAngle(calc::Angle a);

    // Runs `work` on the calculating thread and gives the answer back here,
    // unless `context` is gone by then.
    template <typename Work, typename Done>
    void run(QObject *context, Work work, Done done)
    {
        QMetaObject::invokeMethod(m_worker, [=, guard = QPointer<QObject>(context)]() mutable {
            auto result = work();
            QMetaObject::invokeMethod(this, [guard, done, result = std::move(result)]() mutable {
                if (guard) done(std::move(result));
            }, Qt::QueuedConnection);
        }, Qt::QueuedConnection);
    }
    void stop();

Q_SIGNALS:
    void lookChanged();
    void languageChanged();
    void formatChanged();
    void angleChanged();

private:
    App();
    QThread m_thread;
    QObject *m_worker;
};

QString errorText(calc::Err e, const QString &what = {});
QIcon icon(const QString &name, const QColor &c);
bool reducedMotion();

// A line for expressions and numbers: the decimal key writes the right sign,
// * and / become × and ÷, and pasted text is cleaned.
class NumEdit : public QLineEdit
{
    Q_OBJECT
public:
    explicit NumEdit(QWidget *parent = nullptr);
    void type(const QString &s); // from a key on screen
    bool raw = false;            // number bases: keep what is typed
protected:
    void keyPressEvent(QKeyEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *e) override;
    void focusInEvent(QFocusEvent *e) override;
Q_SIGNALS:
    void pasted();
public:
    void pasteClean();
    static QPointer<NumEdit> last; // where on-screen keys write
};

class Key : public QAbstractButton
{
    Q_OBJECT
public:
    enum Role { Digit, Operator, Function, Equals, Clear };
    Key(const QString &label, Role role, QWidget *parent = nullptr);
    Role role;
    QString insert;     // what it writes
    qreal scale = 1;    // of the label
    QSize sizeHint() const override { return {48, 40}; }
    QSize minimumSizeHint() const override { return {28, 26}; }
    void flash();       // the same key pressed on the keyboard
    static void paintKey(QPainter &p, QRectF r, const Look &l, Role role, const QString &label, const QFont &font,
                         bool down, bool hover, bool focus, bool checked);
protected:
    void paintEvent(QPaintEvent *) override;
    void enterEvent(QEnterEvent *e) override { QAbstractButton::enterEvent(e); update(); }
    void leaveEvent(QEvent *e) override { QAbstractButton::leaveEvent(e); update(); }
private:
    bool m_flash = false;
};

// Text that shrinks to fit, then scrolls away on the left; a click copies it.
class ResultLabel : public QWidget
{
    Q_OBJECT
public:
    explicit ResultLabel(QWidget *parent = nullptr);
    void set(const QString &text, const QString &copy, bool dim, bool error = false);
    void setNote(const QString &text); // small, before it: "≈ 22/7", "Copied"
    QString copyText() const { return m_copy; }
    void copy();
    void rise();
    qreal big = 40;
    bool plainStyle = false; // on a page instead of the display
    QSize sizeHint() const override { return {200, int(big * 1.45)}; }
protected:
    void paintEvent(QPaintEvent *) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *e) override;
private:
    QString m_text, m_copy, m_note;
    bool m_dim = true, m_error = false;
    qreal m_shift = 0;
    QTimer *m_noteTimer;
    QString m_savedNote;
};

// "Mean ........ 12.5": click or Enter copies the value.
class ResultRow : public QAbstractButton
{
    Q_OBJECT
public:
    ResultRow(const QString &label, QWidget *parent = nullptr);
    void set(const QString &value, const QString &copy = {});
    void setValue(const calc::Value &v);
    void setLabel(const QString &l) { m_label = l; setAccessibleName(l + u' ' + m_value); update(); }
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return {120, sizeHint().height()}; }
    bool strong = false;
protected:
    void paintEvent(QPaintEvent *) override;
private:
    QString m_label, m_value, m_copy;
    bool m_copied = false;
};

// The style sheet takes the arrow away; this draws it.
void drawArrow(QWidget *w);
QComboBox *combo(const QStringList &items, const QString &accessibleName);
QFont displayFont(const QString &text, qreal px); // segments when the look has them
