// The calculating core. What the user types never reaches libqalculate as is:
// parse() decides what it means and rejects what it does not know, and
// evaluate() hands over a fully parenthesised expression in a fixed notation.
#pragma once
#include <QString>
#include <QStringList>
#include <QVector>
#include <gmpxx.h>
#include <memory>
#include <optional>

namespace calc {

enum class Angle { Deg, Rad, Grad };

enum class Err {
    None, Empty, Syntax, Paren, Unknown, Args, // while reading
    DivZero, Domain, TooBig, Timeout, NoResult // while calculating
};

struct Node {
    enum Kind { Num, Const, Var, Ans, Neg, Add, Sub, Mul, Div, Mod, Pow, Fact, Percent, Func } kind;
    QString text; // digits, or the name
    std::vector<std::unique_ptr<Node>> kids;
    int pos = 0;
};
using NodePtr = std::unique_ptr<Node>;

struct Parsed {
    NodePtr root;
    Err err = Err::None;
    int pos = 0;      // where the problem is
    QString what;     // the name that is not known
    explicit operator bool() const { return root != nullptr; }
};

// A decimal number: 0.d1d2d3… × 10^exp, cut (not rounded) after the digits
// that are certain; `more` tells that something nonzero follows.
struct Dec {
    bool neg = false;
    bool more = false;
    QByteArray digits; // no leading or trailing zeros; empty is zero
    long exp = 0;
    bool zero() const { return digits.isEmpty(); }
};

struct Value {
    Err err = Err::None;
    int pos = 0;
    QString what;
    Dec re, im;
    QString fraction; // "22/7" when the result is exactly that
    std::optional<mpq_class> exact; // when it is a fraction
    QString canon;    // the exact value again, to go on calculating with it
    bool ok() const { return err == Err::None; }
};

struct Format {
    QChar decimal = u'.';
    QString group = QStringLiteral(",");
    int digits = 14;
    enum Notation { Auto, Scientific, Engineering } notation = Auto;
    bool operator==(const Format &) const = default;
};

// `decimal` is the separator used in the text ('.' or ','). ';' separates
// arguments, and so does ',' when the decimal separator is '.'.
Parsed parse(const QString &text, QChar decimal = u'.', bool allowX = false);

// ans: the canon of an earlier Value. maxMs: give up after that long.
Value evaluate(const Node &n, Angle angle, const QString &ans = {}, int maxMs = 5000);
Value evaluate(const QString &text, QChar decimal, Angle angle, const QString &ans = {}, int maxMs = 5000);
// Already canonical text: digits, + - * / ^ and parentheses, made by the app.
Value evaluateCanon(const QString &canon, int maxMs = 5000);
// `value` stands for Ans, and for x when there is one.
QString toCanon(const Node &n, Angle angle, const QString &value);

// Plain double arithmetic, for drawing. NaN where there is no real value.
double quick(const Node &n, double x, Angle angle);

struct Solutions {
    Err err = Err::None;
    int pos = 0;
    QString what;
    QVector<Value> values;
    bool always = false;  // true for any x
    bool searched = false; // found numerically: there may be more
};
// "x^2 = 4", or an expression taken as equal to zero.
Solutions solve(const QString &text, QChar decimal, Angle angle, int maxMs = 8000);

// For people: grouped, rounded half away from zero.
QString format(const Dec &d, const Format &f);
QString format(const Value &v, const Format &f);
// For other programs and for typing again: no grouping, E notation.
QString plain(const Value &v, const Format &f);

// Turns pasted text into what the entry accepts ("$1.234,56" -> "1234,56").
QString cleanPaste(QString text, QChar decimal);

// The same expression written with another decimal separator. Where the
// decimal is "." a "," separates arguments; afterwards that is always ";".
QString relocalize(QString text, QChar from, QChar to);
// "1234567" -> "1,234,567"; a sign in front stays outside.
QString groupDigits(QString digits, const QString &separator, int step = 3);

// Stops the running calculation, from another thread; allow() lets the next one run.
void abort();
void allow();
} // namespace calc
