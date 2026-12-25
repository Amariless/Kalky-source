#pragma once
#include "tools.h"
#include "ui.h"
#include <QElapsedTimer>
#include <QLabel>
#include <QScrollArea>
#include <functional>

struct Entry {
    QString expr; // decimal point ".", whatever the region
    calc::Value value;
    QString mode;
};

// One line of JSON per calculation; written at once, so nothing is lost.
class History : public QObject
{
    Q_OBJECT
public:
    explicit History(QObject *parent);
    void add(const Entry &e);
    void remove(int i);
    void clear();
    QVector<Entry> items; // oldest first
    static QString localExpr(const Entry &e);
Q_SIGNALS:
    void changed();
private:
    void rewrite();
    QString m_path;
};

class Page : public QWidget
{
    Q_OBJECT
public:
    using QWidget::QWidget;
    virtual void activate() {}                 // shown: put the cursor in place
    virtual bool insertText(const QString &) { return false; } // from the side panel
    virtual void useEntry(const Entry &) {}
};

class CalcPage : public Page
{
    Q_OBJECT
public:
    CalcPage(History *h, QWidget *parent = nullptr);
    void setScientific(bool on);
    void activate() override;
    bool insertText(const QString &t) override;
    void useEntry(const Entry &e) override;
    void setText(const QString &t);
Q_SIGNALS:
    void wantFunctions();
protected:
    void resizeEvent(QResizeEvent *) override;
    bool eventFilter(QObject *o, QEvent *e) override;
private:
    void press(Key *k);
    void beforeTyping(const QString &s);
    void live();
    void commit();
    void show(const calc::Value &v, bool dim);
    void relabel();
    void arrange();
    Key *key(const QString &label, Key::Role r, const QString &insert, const char *name = nullptr);
    History *m_history;
    NumEdit *m_entry;
    ResultLabel *m_result;
    QAbstractButton *m_angle;
    QWidget *m_fnBox, *m_pad;
    class QGridLayout *m_fnGrid;
    class QBoxLayout *m_keys;
    QVector<Key *> m_fn, m_all;
    Key *m_inv, *m_hyp;
    QTimer *m_wait;
    bool m_sci = false, m_wide = false, m_committed = false, m_busy = false;
    int m_serial = 0, m_back = -1;
    QString m_ans, m_draft;
};

Page *makeToolPage(int mode, QWidget *parent); // every mode but the first two
struct Mode { const char *id, *icon, *name; };
const QVector<Mode> &modes();
