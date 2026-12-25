#include "engine.h"

#include <libqalculate/qalculate.h>

#include <QHash>
#include <QRegularExpression>
#include <atomic>
#include <chrono>
#include <cmath>
#include <functional>

namespace calc {
namespace {

struct Fn { int min, max; };
const QHash<QString, Fn> &functions()
{
    static const QHash<QString, Fn> f{
        {"sin", {1, 1}}, {"cos", {1, 1}}, {"tan", {1, 1}}, {"asin", {1, 1}}, {"acos", {1, 1}}, {"atan", {1, 1}},
        {"sinh", {1, 1}}, {"cosh", {1, 1}}, {"tanh", {1, 1}}, {"asinh", {1, 1}}, {"acosh", {1, 1}}, {"atanh", {1, 1}},
        {"ln", {1, 1}}, {"log", {1, 2}}, {"log2", {1, 1}}, {"exp", {1, 1}},
        {"sqrt", {1, 1}}, {"cbrt", {1, 1}}, {"root", {2, 2}}, {"abs", {1, 1}}, {"sign", {1, 1}},
        {"floor", {1, 1}}, {"ceil", {1, 1}}, {"trunc", {1, 1}}, {"frac", {1, 1}}, {"round", {1, 2}},
        {"gamma", {1, 1}}, {"ncr", {2, 2}}, {"npr", {2, 2}},
        {"gcd", {2, 99}}, {"lcm", {2, 99}}, {"min", {1, 99}}, {"max", {1, 99}}, {"mod", {2, 2}}};
    return f;
}

const QStringList &names() // longest first, so "sinh" wins over "sin"
{
    static const QStringList l = [] {
        QStringList n = functions().keys();
        n << "pi" << "e" << "phi" << "i" << "x" << "ans";
        std::sort(n.begin(), n.end(), [](const QString &a, const QString &b) {
            return a.size() != b.size() ? a.size() > b.size() : a < b;
        });
        return n;
    }();
    return l;
}

NodePtr mk(Node::Kind k, int pos, NodePtr a = {}, NodePtr b = {})
{
    auto n = std::make_unique<Node>();
    n->kind = k;
    n->pos = pos;
    if (a) n->kids.push_back(std::move(a));
    if (b) n->kids.push_back(std::move(b));
    return n;
}

struct Parser {
    struct Tok { QChar t; QString s; int pos; }; // t: 'n' number, 'a' name, 0 end, or the operator
    QVector<Tok> toks;
    int at = 0, depth = 0;
    bool allowX;
    Parsed out;

    bool fail(Err e, int pos, const QString &what = {})
    {
        if (out.err == Err::None) { out.err = e; out.pos = pos; out.what = what; }
        return false;
    }
    static bool digit(QChar c) { return c >= u'0' && c <= u'9'; }

    bool lex(const QString &s, QChar dec)
    {
        static const QString sup = QStringLiteral("⁰¹²³⁴⁵⁶⁷⁸⁹");
        const int n = int(s.size());
        for (int i = 0; i < n;) {
            const QChar c = s[i];
            const int start = i;
            if (c.isSpace()) { ++i; continue; }
            if (digit(c) || c == dec) {
                QString num;
                int dots = 0, ds = 0;
                while (i < n && (digit(s[i]) || s[i] == dec)) {
                    if (s[i] == dec) { ++dots; num += u'.'; } else { ++ds; num += s[i]; }
                    ++i;
                }
                if (dots > 1 || !ds) return fail(Err::Syntax, start);
                if (i < n && (s[i] == u'e' || s[i] == u'E')) {
                    int j = i + 1;
                    if (j < n && (s[j] == u'+' || s[j] == u'-' || s[j] == u'−')) ++j;
                    if (j < n && digit(s[j])) {
                        num += s[i + 1] == u'−' || s[i + 1] == u'-' ? QStringLiteral("E-") : QStringLiteral("E");
                        const int from = j;
                        while (j < n && digit(s[j])) num += s[j++];
                        if (j - from > 7) return fail(Err::TooBig, start);
                        i = j;
                    } else if (s[i] == u'E') {
                        return fail(Err::Syntax, i);
                    }
                }
                toks.push_back({u'n', num, start});
                continue;
            }
            if (sup.contains(c)) { // x² is x^2
                QString num;
                while (i < n && sup.contains(s[i])) num += QString::number(sup.indexOf(s[i++]));
                toks.push_back({u'^', {}, start});
                toks.push_back({u'n', num, start});
                continue;
            }
            if (c.isLetter()) {
                static const QHash<QChar, QString> one{{u'π', "pi"}, {u'ℯ', "e"}, {u'φ', "phi"}};
                if (one.contains(c)) { toks.push_back({u'a', one[c], start}); ++i; continue; }
                int end = i;
                while (end < n && s[end].isLetter() && !one.contains(s[end])) ++end;
                const QString word = s.mid(i, end - i).toLower();
                bool found = false;
                for (const QString &name : names()) {
                    // log2 is the only name with a digit
                    if (name == u"log2" ? s.mid(i, 4).toLower() == name && i + 4 < n && s[i + 4] == u'('
                                        : word.startsWith(name)) {
                        if (name == u"x" && !allowX) continue;
                        // A letter that starts an unknown word is not a constant.
                        if (name.size() == 1 && word.size() > 1) {
                            bool rest = false;
                            for (const QString &m : names()) rest = rest || (m.size() > 1 && word.mid(1).startsWith(m));
                            if (!rest) continue;
                        }
                        toks.push_back({u'a', name, start});
                        i += int(name.size());
                        found = true;
                        break;
                    }
                }
                if (!found) return fail(Err::Unknown, start, s.mid(i, end - i));
                continue;
            }
            QChar t = c;
            if (c == u'×' || c == u'·' || c == u'∙') t = u'*';
            else if (c == u'÷' || c == u'∕' || c == u'⁄') t = u'/';
            else if (c == u'−' || c == u'–') t = u'-';
            else if (c == u',' && dec != u',') t = u';';
            if (c == u'*' && i + 1 < n && s[i + 1] == u'*') { t = u'^'; ++i; }
            if (!QStringLiteral("+-*/^()!%;√∛").contains(t)) return fail(Err::Syntax, start);
            toks.push_back({t, {}, start});
            ++i;
        }
        toks.push_back({QChar(0), {}, n});
        return true;
    }

    const Tok &cur() const { return toks[at]; }
    bool is(char16_t c) const { return cur().t == QChar(c); }

    NodePtr sum()
    {
        struct Guard { int &d; ~Guard() { --d; } } g{++depth};
        if (depth > 200) { fail(Err::TooBig, cur().pos); return {}; }
        NodePtr l = product();
        while (l && (is(u'+') || is(u'-'))) {
            const bool add = is(u'+');
            const int pos = toks[at++].pos;
            NodePtr r = product();
            if (!r) return {};
            l = mk(add ? Node::Add : Node::Sub, pos, std::move(l), std::move(r));
        }
        return l;
    }
    bool startsValue() const
    {
        return is(u'a') || is(u'(') || is(u'√') || is(u'∛');
    }
    NodePtr product()
    {
        NodePtr l = unary();
        while (l) {
            const int pos = cur().pos;
            Node::Kind k = Node::Mul;
            if (is(u'*')) ++at;
            else if (is(u'/')) { k = Node::Div; ++at; }
            else if (is(u'a') && cur().s == u"mod" && toks[at + 1].t != u'(') { k = Node::Mod; ++at; }
            else if (is(u'a') && cur().s == u"mod") { // 7 mod (2+3): infix when a value stands before it
                k = Node::Mod; ++at;
            }
            else if (startsValue()) { // 2π, 2(3+4)
                NodePtr r = power();
                if (!r) return {};
                l = mk(Node::Mul, pos, std::move(l), std::move(r));
                continue;
            }
            else if (is(u'n')) { fail(Err::Syntax, pos); return {}; } // 2 3, (2)3
            else break;
            NodePtr r = unary();
            if (!r) return {};
            l = mk(k, pos, std::move(l), std::move(r));
        }
        return l;
    }
    NodePtr unary()
    {
        int neg = 0;
        const int pos = cur().pos;
        while (is(u'-') || is(u'+')) neg += toks[at++].t == u'-';
        NodePtr n = power();
        if (n && neg % 2) n = mk(Node::Neg, pos, std::move(n));
        return n;
    }
    NodePtr power()
    {
        NodePtr b = postfix();
        if (b && is(u'^')) {
            const int pos = toks[at++].pos;
            struct Guard { int &d; ~Guard() { --d; } } g{++depth};
            if (depth > 200) { fail(Err::TooBig, pos); return {}; }
            NodePtr e = unary(); // right to left, and -: 2^-3
            if (!e) return {};
            b = mk(Node::Pow, pos, std::move(b), std::move(e));
            // (2^3)! cannot be written without parentheses, but 5²% can
            while (is(u'%')) b = mk(Node::Percent, toks[at++].pos, std::move(b));
        }
        return b;
    }
    NodePtr postfix()
    {
        NodePtr n = primary();
        while (n && (is(u'!') || is(u'%')))
            n = is(u'!') ? mk(Node::Fact, toks[at++].pos, std::move(n)) : mk(Node::Percent, toks[at++].pos, std::move(n));
        return n;
    }
    NodePtr primary()
    {
        const Tok t = cur();
        if (is(u'n')) {
            ++at;
            NodePtr n = mk(Node::Num, t.pos);
            n->text = t.s;
            return n;
        }
        if (is(u'(')) {
            ++at;
            NodePtr n = sum();
            if (!n) return {};
            if (is(u')')) ++at;
            else if (!is(0)) { fail(Err::Syntax, cur().pos); return {}; } // a ( left open closes at the end
            return n;
        }
        if (is(u'√') || is(u'∛')) {
            ++at;
            struct Guard { int &d; ~Guard() { --d; } } g{++depth};
            if (depth > 200) { fail(Err::TooBig, t.pos); return {}; }
            NodePtr a = primary();
            if (!a) return {};
            NodePtr n = mk(Node::Func, t.pos, std::move(a));
            n->text = t.t == u'√' ? QStringLiteral("sqrt") : QStringLiteral("cbrt");
            return n;
        }
        if (is(u'a')) {
            ++at;
            const auto f = functions().constFind(t.s);
            if (f == functions().constEnd()) {
                NodePtr n = mk(t.s == u"x" ? Node::Var : t.s == u"ans" ? Node::Ans : Node::Const, t.pos);
                n->text = t.s;
                return n;
            }
            if (!is(u'(')) { fail(Err::Paren, t.pos, t.s); return {}; }
            ++at;
            NodePtr n = mk(Node::Func, t.pos);
            n->text = t.s;
            for (;;) {
                NodePtr a = sum();
                if (!a) return {};
                n->kids.push_back(std::move(a));
                if (is(u';')) { ++at; continue; }
                if (is(u')')) ++at;
                else if (!is(0)) { fail(Err::Syntax, cur().pos); return {}; }
                break;
            }
            const int c = int(n->kids.size());
            if (c < f->min || c > f->max) { fail(Err::Args, t.pos, t.s); return {}; }
            return n;
        }
        fail(is(u')') ? Err::Paren : Err::Syntax, t.pos);
        return {};
    }
};

// ---- libqalculate ----------------------------------------------------------

Calculator *lib()
{
    static Calculator *c = [] {
        auto *q = new Calculator(true); // ignore the locale
        q->loadGlobalDefinitions();
        q->useIntervalArithmetic(true);
        q->setTemperatureCalculationMode(TEMPERATURE_CALCULATION_ABSOLUTE);
        return q;
    }();
    return c;
}

EvaluationOptions options(bool exact)
{
    EvaluationOptions eo;
    eo.approximation = exact ? APPROXIMATION_TRY_EXACT : APPROXIMATION_APPROXIMATE;
    eo.interval_calculation = INTERVAL_CALCULATION_INTERVAL_ARITHMETIC;
    eo.auto_post_conversion = POST_CONVERSION_NONE;
    eo.allow_infinite = false;
    ParseOptions &p = eo.parse_options;
    p.units_enabled = false;
    p.unknowns_enabled = false;
    p.angle_unit = ANGLE_UNIT_RADIANS;
    p.dot_as_separator = false;
    p.comma_as_separator = false;
    p.limit_implicit_multiplication = false;
    p.parsing_mode = PARSING_MODE_CONVENTIONAL;
    return eo;
}

enum class Fit { Good, Wider, Bad };
constexpr int Certain = 60; // digits kept of an inexact result

QByteArray text(mpz_srcptr z) { return QByteArray::fromStdString(mpz_class(z).get_str()); }

// A decimal number as canonical text.
QString canonDec(const Dec &d, int maxDigits)
{
    return d.zero() ? QStringLiteral("(0)")
        : QStringLiteral("(%1(0.%2E%3))").arg(d.neg ? "0-" : "", QString::fromLatin1(d.digits.left(maxDigits))).arg(d.exp);
}

// Digits of an exact fraction, cut after `max` of them.
Dec digitsOf(const mpq_t q, size_t max)
{
    Dec d;
    if (mpq_sgn(q) == 0) return d;
    d.neg = mpq_sgn(q) < 0;
    mpz_t n, m, r;
    mpz_inits(n, m, r, nullptr);
    mpz_abs(n, mpq_numref(q));
    mpz_set(m, mpq_denref(q));
    if (mpz_cmp_ui(m, 1) == 0) {
        d.digits = text(n);
        d.exp = d.digits.size();
    } else {
        // Scale so that the whole part of n/m has at least max digits.
        const long have = long(mpz_sizeinbase(n, 10)) - long(mpz_sizeinbase(m, 10));
        const long shift = long(max) + 2 - have;
        mpz_ui_pow_ui(r, 10, (unsigned long)std::labs(shift));
        if (shift >= 0) mpz_mul(n, n, r); else mpz_mul(m, m, r);
        mpz_tdiv_qr(n, r, n, m);
        d.more = mpz_sgn(r) != 0;
        d.digits = text(n);
        d.exp = d.digits.size() - shift;
    }
    mpz_clears(n, m, r, nullptr);
    while (d.digits.endsWith('0')) d.digits.chop(1);
    return d;
}

// The digits both ends of the interval agree on. `last`: no more precision to
// ask for, so ends that are extremely close count as the number between them.
Fit digitsOf(const Number &nr, Dec &d, bool last)
{
    if (nr.isRational()) {
        d = digitsOf(nr.internalRational(), 1000);
        return Fit::Good;
    }
    if (!nr.isFloatingPoint()) return Fit::Bad;
    const mpfr_t &lo = nr.internalLowerFloat(), &hi = nr.internalUpperFloat();
    if (!mpfr_number_p(lo) || !mpfr_number_p(hi)) return Fit::Bad;
    const int sl = mpfr_sgn(lo), sh = mpfr_sgn(hi);
    if (sl != sh || sl == 0) {
        if (sl == 0 && sh == 0) { d = {}; return Fit::Good; }
        if (!last) return Fit::Wider;
        // Nothing but zero can be told from zero after hundreds of digits.
        const bool tiny = (!sl || mpfr_get_exp(lo) < -600) && (!sh || mpfr_get_exp(hi) < -600);
        d = {};
        return tiny ? Fit::Good : Fit::Bad;
    }
    mpfr_exp_t el = 0, eh = 0;
    char *a = mpfr_get_str(nullptr, &el, 10, Certain, lo, MPFR_RNDZ);
    char *b = mpfr_get_str(nullptr, &eh, 10, Certain, hi, MPFR_RNDZ);
    const bool same = el == eh && !strcmp(a, b);
    Fit fit = Fit::Good;
    if (same) {
        d.neg = sl < 0;
        d.digits = a + (sl < 0);
        d.exp = el;
        d.more = true;
        while (d.digits.endsWith('0')) d.digits.chop(1);
    } else if (!last) {
        fit = Fit::Wider;
    } else { // 1.999…9 and 2.000…1: the number between them, if they are close
        mpfr_t mid, w;
        mpfr_inits2(4096, mid, w, nullptr);
        mpfr_sub(w, hi, lo, MPFR_RNDU);
        mpfr_add(mid, hi, lo, MPFR_RNDN);
        mpfr_div_2ui(mid, mid, 1, MPFR_RNDN);
        if (!mpfr_zero_p(w) && mpfr_get_exp(w) > mpfr_get_exp(mid) - 600) {
            fit = Fit::Bad;
        } else {
            mpfr_exp_t e = 0;
            char *c = mpfr_get_str(nullptr, &e, 10, Certain, mid, MPFR_RNDN);
            d.neg = sl < 0;
            d.digits = c + (sl < 0);
            d.exp = e;
            while (d.digits.endsWith('0')) d.digits.chop(1);
            mpfr_free_str(c);
        }
        mpfr_clears(mid, w, nullptr);
    }
    mpfr_free_str(a);
    mpfr_free_str(b);
    return fit;
}

std::atomic<bool> stopped{false};

struct Clock { // one time budget for several steps
    std::chrono::steady_clock::time_point end;
    explicit Clock(int ms) : end(std::chrono::steady_clock::now() + std::chrono::milliseconds(ms)) {}
    int left() const
    {
        if (stopped) return 0;
        return int(std::chrono::duration_cast<std::chrono::milliseconds>(end - std::chrono::steady_clock::now()).count());
    }
};

bool eval(MathStructure &m, const EvaluationOptions &eo, const Clock &clock)
{
    const int ms = clock.left();
    if (ms <= 0) return false;
    CALCULATOR->startControl(ms);
    m.eval(eo);
    const bool ok = !CALCULATOR->aborted();
    CALCULATOR->stopControl();
    return ok;
}

Err why() // what libqalculate complained about
{
    Err e = Err::NoResult;
    for (CalculatorMessage *msg = CALCULATOR->message(); msg; msg = CALCULATOR->nextMessage()) {
        const QString s = QString::fromStdString(msg->message()).toLower();
        if (s.contains("division by zero") || s.contains("divide by zero")) e = Err::DivZero;
        else if (s.contains("floating point overflow") || s.contains("too large")) e = Err::TooBig;
    }
    return e;
}

Value number(const MathStructure &simplified, const MathStructure &source, const Clock &clock)
{
    Value v;
    static const int steps[] = {80, 300, 1200};
    for (int precision : steps) {
        MathStructure m(precision == steps[0] ? simplified : source);
        if (!m.isNumber() || m.number().isFloatingPoint() || precision > steps[0]) {
            CALCULATOR->setPrecision(precision);
            const bool ok = eval(m, options(false), clock);
            if (!ok) { v.err = Err::Timeout; return v; }
        }
        if (!m.isNumber()) { v.err = why(); return v; }
        const Number &n = m.number();
        const bool last = precision == steps[2];
        const Fit r = digitsOf(n.realPart(), v.re, last);
        const Fit i = n.hasImaginaryPart() ? digitsOf(n.imaginaryPart(), v.im, last) : Fit::Good;
        if (r == Fit::Bad || i == Fit::Bad) {
            v.err = n.includesInfinity() ? Err::TooBig : Err::NoResult;
            return v;
        }
        if (r == Fit::Good && i == Fit::Good) return v;
    }
    v.err = Err::NoResult;
    return v;
}

Value run(const QString &canon, int maxMs)
{
    lib();
    Clock clock(maxMs);
    CALCULATOR->clearMessages();
    CALCULATOR->setPrecision(80);
    const EvaluationOptions eo = options(true);
    MathStructure m;
    CALCULATOR->parse(&m, canon.toStdString(), eo.parse_options);
    const MathStructure source(m);
    Value v;
    if (!eval(m, eo, clock)) { v.err = Err::Timeout; return v; }
    if (m.isUndefined()) { v.err = why(); return v; }
    // More precision has to start from what was written, not from a float.
    v = number(m, source, clock);
    if (!v.ok()) return v;
    if (m.isNumber() && m.number().isRational()) {
        const mpq_t &q = m.number().internalRational();
        v.exact = mpq_class(q);
        const QString a = QString::fromLatin1(text(mpq_numref(q))), b = QString::fromLatin1(text(mpq_denref(q)));
        v.canon = QStringLiteral("((%1)/(%2))").arg(a, b);
        if (b != u"1" && a.size() + b.size() < 24) v.fraction = a + u'/' + b;
    } else {
        v.canon = u'(' + canon + u')';
    }
    if (v.canon.size() > 4000) // too long to carry along: its digits do
        v.canon = QStringLiteral("(%1+i*%2)").arg(canonDec(v.re, Certain), canonDec(v.im, Certain));
    return v;
}

} // namespace

Parsed parse(const QString &text, QChar decimal, bool allowX)
{
    Parser p;
    p.allowX = allowX;
    if (text.trimmed().isEmpty()) { p.out.err = Err::Empty; return std::move(p.out); }
    if (text.size() > 20000) { p.out.err = Err::TooBig; return std::move(p.out); }
    if (!p.lex(text, decimal)) return std::move(p.out);
    NodePtr n = p.sum();
    if (n && !p.is(0)) { p.fail(p.is(u')') ? Err::Paren : Err::Syntax, p.cur().pos); n.reset(); }
    p.out.root = std::move(n);
    return std::move(p.out);
}

QString toCanon(const Node &n, Angle angle, const QString &value)
{
    auto k = [&](size_t i) { return toCanon(*n.kids[i], angle, value); };
    auto two = [&](const char *op) { return u'(' + k(0) + QLatin1String(op) + k(1) + u')'; };
    auto modulo = [&] { return QStringLiteral("(%1-%2*floor(%1/%2))").arg(k(0), k(1)); };
    switch (n.kind) {
    case Node::Num: return u'(' + n.text + u')';
    case Node::Const:
        return n.text == u"phi" ? QStringLiteral("((1+sqrt(5))/2)") : u'(' + n.text + u')';
    case Node::Var: return value.isEmpty() ? QStringLiteral("x") : value;
    case Node::Ans: return value.isEmpty() ? QStringLiteral("(0)") : value;
    case Node::Neg: return QStringLiteral("(0-") + k(0) + u')';
    case Node::Add:
    case Node::Sub: // 50 + 10 % adds ten per cent of 50
        if (n.kids[1]->kind == Node::Percent)
            return QStringLiteral("(%1*(1%2%3/100))").arg(k(0), QString(n.kind == Node::Add ? u'+' : u'-'),
                                                          toCanon(*n.kids[1]->kids[0], angle, value));
        return two(n.kind == Node::Add ? "+" : "-");
    case Node::Mul: return two("*");
    case Node::Div: return two("/");
    case Node::Mod: return modulo();
    case Node::Pow: return two("^");
    case Node::Fact: return QStringLiteral("factorial(") + k(0) + u')';
    case Node::Percent: return u'(' + k(0) + QStringLiteral("/100)");
    case Node::Func: break;
    }
    const QString &f = n.text;
    const QString turn = angle == Angle::Deg ? QStringLiteral("*pi/180") : angle == Angle::Grad ? QStringLiteral("*pi/200") : QString();
    const QString back = angle == Angle::Deg ? QStringLiteral("*180/pi") : angle == Angle::Grad ? QStringLiteral("*200/pi") : QString();
    if (f == u"sin" || f == u"cos" || f == u"tan") return f + u'(' + k(0) + turn + u')';
    if (f == u"asin" || f == u"acos" || f == u"atan") return u'(' + f + u'(' + k(0) + u')' + back + u')';
    if (f == u"log") return n.kids.size() == 1 ? QStringLiteral("log10(%1)").arg(k(0)) : QStringLiteral("log(%1, %2)").arg(k(0), k(1));
    if (f == u"exp") return QStringLiteral("(e^%1)").arg(k(0));
    if (f == u"sign") return QStringLiteral("sgn(%1)").arg(k(0));
    if (f == u"frac") return QStringLiteral("(%1-trunc(%1))").arg(k(0));
    if (f == u"round") { // half away from zero
        const QString scale = n.kids.size() == 2 ? QStringLiteral("(10^%1)").arg(k(1)) : QStringLiteral("(1)");
        return QStringLiteral("(sgn(%1)*floor(abs(%1)*%2+1/2)/%2)").arg(k(0), scale);
    }
    if (f == u"mod") return modulo();
    if (f == u"root") return QStringLiteral("root(%1, %2)").arg(k(0), k(1));
    if (f == u"ncr") return QStringLiteral("comb(%1, %2)").arg(k(0), k(1));
    if (f == u"npr") return QStringLiteral("perm(%1, %2)").arg(k(0), k(1));
    if (f == u"gcd" || f == u"lcm" || f == u"min" || f == u"max") {
        QString s = k(0);
        if (f == u"gcd" || f == u"lcm") {
            for (size_t i = 1; i < n.kids.size(); ++i) s = QStringLiteral("%1(%2, %3)").arg(f, s, k(i));
            return s;
        }
        for (size_t i = 1; i < n.kids.size(); ++i) s += QStringLiteral(", ") + k(i);
        return QStringLiteral("%1([%2])").arg(f, s);
    }
    return f + u'(' + k(0) + u')'; // ln, log2, sqrt, cbrt, abs, floor, ceil, trunc, gamma, hyperbolic
}

namespace {
// What libqalculate would answer in its own way, or not say clearly why not.
Err checkDomain(const Node &n, Angle angle, const QString &ans, const Clock &clock)
{
    for (const auto &k : n.kids)
        if (const Err e = checkDomain(*k, angle, ans, clock); e != Err::None) return e;
    auto value = [&](size_t i) { return run(toCanon(*n.kids[i], angle, ans), std::max(1, clock.left())); };
    auto whole = [](const Value &v) { return v.im.zero() && !v.re.more && v.re.exp >= v.re.digits.size(); };
    auto literal = [](const Node &k) { return k.kind == Node::Num; };
    if (n.kind == Node::Div || n.kind == Node::Mod || (n.kind == Node::Func && n.text == u"mod")) {
        if (literal(*n.kids[1]) && n.kids[1]->text.contains(QRegularExpression("^[0.]*[1-9]"))) return Err::None;
        const Value d = value(1);
        if (d.err == Err::Timeout) return d.err;
        if (d.ok() && d.re.zero() && d.im.zero()) return Err::DivZero;
    }
    if (n.kind == Node::Pow) {
        const Value b = value(0);
        if (b.ok() && b.re.zero() && b.im.zero()) {
            const Value e = value(1);
            if (e.ok() && e.re.zero() && e.im.zero()) return Err::Domain; // 0^0
            if (e.ok() && e.re.neg) return Err::DivZero;
        }
    }
    if (n.kind == Node::Fact) {
        const Value a = value(0);
        if (a.ok() && (!whole(a) || a.re.neg)) return Err::Domain;
        if (a.ok() && a.re.exp > 6) return Err::TooBig;
    }
    if (n.kind != Node::Func) return Err::None;
    const QString &f = n.text;
    if (f == u"ln" || f == u"log" || f == u"log2") {
        const Value a = value(0);
        if (a.ok() && a.re.zero() && a.im.zero()) return Err::Domain;
        if (n.kids.size() == 2) {
            const Value b = value(1);
            if (b.ok() && (!b.im.zero() || b.re.neg || b.re.zero() || (b.re.digits == "1" && b.re.exp == 1))) return Err::Domain;
        }
    }
    if (f == u"tan") {
        const Value c = run(QStringLiteral("cos(") + toCanon(n, angle, ans).mid(4), std::max(1, clock.left()));
        if (c.ok() && c.re.zero() && c.im.zero()) return Err::Domain;
    }
    if (f == u"gamma") {
        const Value a = value(0);
        if (a.ok() && whole(a) && (a.re.neg || a.re.zero())) return Err::Domain;
        if (a.ok() && !a.re.neg && a.re.exp > 6) return Err::TooBig;
    }
    if (f == u"asin" || f == u"acos" || f == u"atanh" || f == u"acosh") {
        // Outside these ranges books disagree on the sign of the complex answer.
        const Value a = value(0);
        const bool one = a.re.digits == "1" && a.re.exp == 1 && !a.re.more;
        const bool small = a.re.exp <= 0; // below 1 in size
        if (a.ok() && a.im.zero()) {
            if (f == u"acosh" ? a.re.neg || (small && !one) : f == u"atanh" ? !small : !small && !one) return Err::Domain;
        }
    }
    if (f == u"ncr" || f == u"npr" || f == u"gcd" || f == u"lcm") {
        for (size_t i = 0; i < n.kids.size(); ++i) {
            const Value a = value(i);
            if (a.ok() && (!whole(a) || (a.re.neg && f[0] == u'n'))) return Err::Domain;
            if (a.ok() && f[0] == u'n' && a.re.exp > 6) return Err::TooBig;
        }
    }
    if (f == u"root" || (f == u"round" && n.kids.size() == 2)) {
        const Value a = value(1);
        if (a.ok() && (!whole(a) || (f == u"root" && (a.re.neg || a.re.zero())))) return Err::Domain;
        if (a.ok() && a.re.exp > 4) return Err::TooBig;
    }
    return Err::None;
}
} // namespace

Value evaluate(const Node &n, Angle angle, const QString &ans, int maxMs)
{
    const Clock clock(maxMs);
    Value v;
    v.err = checkDomain(n, angle, ans, clock);
    if (!v.ok()) return v;
    return run(toCanon(n, angle, ans), std::max(1, clock.left()));
}

Value evaluate(const QString &text, QChar decimal, Angle angle, const QString &ans, int maxMs)
{
    const Parsed p = parse(text, decimal);
    if (p) return evaluate(*p.root, angle, ans, maxMs);
    Value v;
    v.err = p.err;
    v.pos = p.pos;
    v.what = p.what;
    return v;
}

Value evaluateCanon(const QString &canon, int maxMs) { return run(canon, maxMs); }

void abort()
{
    stopped = true;
    if (CALCULATOR) CALCULATOR->abort();
}
void allow() { stopped = false; }

double quick(const Node &n, double x, Angle angle)
{
    auto k = [&](size_t i) { return quick(*n.kids[i], x, angle); };
    const double unit = angle == Angle::Deg ? M_PI / 180 : angle == Angle::Grad ? M_PI / 200 : 1;
    auto modulo = [](double a, double b) { return a - b * std::floor(a / b); };
    switch (n.kind) {
    case Node::Num: return n.text.toDouble();
    case Node::Const: return n.text == u"pi" ? M_PI : n.text == u"e" ? M_E : n.text == u"phi" ? (1 + std::sqrt(5.0)) / 2 : NAN;
    case Node::Var: return x;
    case Node::Ans: return NAN;
    case Node::Neg: return -k(0);
    case Node::Add:
    case Node::Sub: {
        const double s = n.kind == Node::Add ? 1 : -1;
        if (n.kids[1]->kind == Node::Percent) return k(0) * (1 + s * k(1));
        return k(0) + s * k(1);
    }
    case Node::Mul: return k(0) * k(1);
    case Node::Div: return k(0) / k(1);
    case Node::Mod: return modulo(k(0), k(1));
    case Node::Pow: return std::pow(k(0), k(1));
    case Node::Fact: { const double a = k(0); return a < 0 || a != std::floor(a) ? NAN : std::tgamma(a + 1); }
    case Node::Percent: return k(0) / 100;
    case Node::Func: break;
    }
    const QString &f = n.text;
    const double a = k(0);
    static const QHash<QString, double (*)(double)> simple{
        {"sinh", std::sinh}, {"cosh", std::cosh}, {"tanh", std::tanh}, {"asinh", std::asinh}, {"acosh", std::acosh},
        {"atanh", std::atanh}, {"ln", std::log}, {"log2", std::log2}, {"exp", std::exp}, {"sqrt", std::sqrt},
        {"cbrt", std::cbrt}, {"abs", std::fabs}, {"floor", std::floor}, {"ceil", std::ceil}, {"trunc", std::trunc},
        {"gamma", std::tgamma}};
    if (const auto it = simple.constFind(f); it != simple.constEnd()) return (*it)(a);
    if (f == u"sin") return std::sin(a * unit);
    if (f == u"cos") return std::cos(a * unit);
    if (f == u"tan") return std::tan(a * unit);
    if (f == u"asin") return std::asin(a) / unit;
    if (f == u"acos") return std::acos(a) / unit;
    if (f == u"atan") return std::atan(a) / unit;
    if (f == u"log") return n.kids.size() == 1 ? std::log10(a) : std::log(a) / std::log(k(1));
    if (f == u"sign") return a > 0 ? 1 : a < 0 ? -1 : a;
    if (f == u"frac") return a - std::trunc(a);
    if (f == u"round") { const double s = n.kids.size() == 2 ? std::pow(10, k(1)) : 1; return std::round(a * s) / s; }
    if (f == u"mod") return modulo(a, k(1));
    if (f == u"root") { const double r = k(1); return a < 0 && std::fmod(r, 2) != 0 ? -std::pow(-a, 1 / r) : std::pow(a, 1 / r); }
    if (f == u"ncr" || f == u"npr") {
        const double r = k(1);
        if (a < 0 || r < 0 || a != std::floor(a) || r != std::floor(r)) return NAN;
        if (r > a) return 0;
        return std::round(std::exp(std::lgamma(a + 1) - std::lgamma(a - r + 1) - (f == u"ncr" ? std::lgamma(r + 1) : 0)));
    }
    double acc = a;
    for (size_t i = 1; i < n.kids.size(); ++i) {
        const double b = k(i);
        if (f == u"min") acc = std::fmin(acc, b);
        else if (f == u"max") acc = std::fmax(acc, b);
        else {
            double p = std::fabs(acc), q = std::fabs(b);
            if (p != std::floor(p) || q != std::floor(q)) return NAN;
            const double prod = p * q;
            while (q > 0) { const double t = std::fmod(p, q); p = q; q = t; }
            acc = f == u"gcd" ? p : p > 0 ? prod / p : 0;
        }
    }
    return acc;
}

// ---- equations --------------------------------------------------------------

namespace {
void collect(const MathStructure &m, std::vector<MathStructure> &out, bool &odd)
{
    if (m.isLogicalOr()) {
        for (size_t i = 0; i < m.size(); ++i) collect(m[i], out, odd);
    } else if (m.isComparison() && m.comparisonType() == COMPARISON_EQUALS && m[0].isVariable()
               && !m[1].contains(m[0], true)) {
        out.push_back(m[1]);
    } else {
        odd = true;
    }
}
double toDouble(const Dec &d)
{
    return d.zero() ? 0 : QByteArray((d.neg ? "-0." : "0.") + d.digits.left(25) + "e" + QByteArray::number(int(d.exp))).toDouble();
}
bool contains(const Node &n, Node::Kind k)
{
    if (n.kind == k) return true;
    for (const auto &c : n.kids) if (contains(*c, k)) return true;
    return false;
}
bool steps(const Node &n) // jumps from value to value as x moves
{
    static const QStringList jumpy{"mod", "floor", "ceil", "trunc", "frac", "round", "sign", "gcd", "lcm"};
    if ((n.kind == Node::Mod || (n.kind == Node::Func && jumpy.contains(n.text))) && contains(n, Node::Var)) return true;
    for (const auto &c : n.kids) if (steps(*c)) return true;
    return false;
}
bool repeats(const Node &n) // sin, cos or tan of something with x
{
    if (n.kind == Node::Func && (n.text == u"sin" || n.text == u"cos" || n.text == u"tan") && contains(n, Node::Var)) return true;
    for (const auto &c : n.kids) if (repeats(*c)) return true;
    return false;
}
} // namespace

Solutions solve(const QString &text, QChar decimal, Angle angle, int maxMs)
{
    Solutions s;
    const Clock clock(maxMs);
    const QStringList sides = text.split(u'=');
    if (sides.size() > 2) { s.err = Err::Syntax; s.pos = int(sides[0].size() + sides[1].size()) + 1; return s; }
    Parsed l = parse(sides[0], decimal, true);
    Parsed r = sides.size() == 2 ? parse(sides[1], decimal, true) : parse(QStringLiteral("0"));
    for (Parsed *p : {&l, &r})
        if (!*p) { s.err = p->err; s.pos = p->pos + (p == &r ? int(sides[0].size()) + 1 : 0); s.what = p->what; return s; }
    const NodePtr f = mk(Node::Sub, 0, std::move(l.root), mk(Node::Add, 0, std::move(r.root), [] { auto z = mk(Node::Num, 0); z->text = "0"; return z; }()));
    if (!contains(*f, Node::Var)) { s.err = Err::Syntax; return s; }
    if (contains(*f, Node::Ans)) { s.err = Err::Unknown; s.what = QStringLiteral("Ans"); return s; }

    lib();
    CALCULATOR->clearMessages();
    CALCULATOR->setPrecision(80);
    const QString canon = toCanon(*f, angle, {});
    EvaluationOptions eo = options(true);
    eo.isolate_x = true;
    eo.isolate_var = CALCULATOR->v_x ? new MathStructure(CALCULATOR->v_x) : nullptr;
    MathStructure m;
    CALCULATOR->parse(&m, (canon + QStringLiteral("=0")).toStdString(), eo.parse_options);
    const bool finished = eval(m, eo, Clock(std::min(clock.left(), maxMs / 2)));
    delete eo.isolate_var;

    std::vector<MathStructure> found;
    bool odd = !finished;
    if (finished && m.isNumber()) {
        if (m.number().isOne()) { s.always = true; return s; }
    } else if (finished) {
        collect(m, found, odd);
    }
    // f at a value: how far from zero, in high precision.
    auto residual = [&](const QString &at) { return run(toCanon(*f, angle, at), std::max(1, clock.left())); };
    auto nearZero = [](const Dec &d) { return d.zero() || d.exp < -20; };
    auto known = [&](double x) {
        for (const Value &v : std::as_const(s.values))
            if (v.im.zero() && std::fabs(toDouble(v.re) - x) <= 1e-7 * std::max(1.0, std::fabs(x))) return true;
        return false;
    };
    for (const MathStructure &sol : found) {
        Value v = number(sol, sol, clock);
        if (v.err == Err::Timeout) { s.err = v.err; return s; }
        if (!v.ok()) { odd = true; continue; }
        v.canon = v.im.zero() ? canonDec(v.re, 1000) : QStringLiteral("(%1+i*%2)").arg(canonDec(v.re, 1000), canonDec(v.im, 1000));
        if (sol.isNumber() && sol.number().isRational()) {
            const Value exact = run(QString::fromStdString(sol.number().numerator().print()) + u'/' + QString::fromStdString(sol.number().denominator().print()), 500);
            if (exact.ok()) { v.canon = exact.canon; v.fraction = exact.fraction; }
        }
        const Value res = residual(v.canon);
        // Every solution is put back into the equation; what does not fit is not shown.
        if (res.ok() && nearZero(res.re) && nearZero(res.im)) s.values.push_back(v);
        else odd = true;
    }

    // Look for real roots where the function changes sign, to catch what the
    // algebra missed or could not do.
    // Trigonometric equations repeat for ever: two turns each way.
    const bool periodic = repeats(*f);
    const double turn = angle == Angle::Deg ? 360 : angle == Angle::Grad ? 400 : 2 * M_PI;
    const bool jumps = steps(*f);
    const double near_ = jumps ? 20 : periodic ? 2.001 * turn : 100;
    QVector<double> grid;
    for (int i = -4000; i <= 4000; ++i) grid.push_back((i + 0.137) * near_ / 4000);
    if (!periodic && !jumps)
        for (double g = 101; g < 1e7; g *= 1.02) { grid.push_back(g); grid.push_front(-g); }
    if (periodic || jumps) odd = true;
    // Where the curve only touches zero there is no change of sign: try the
    // whole numbers and the notable angles.
    if (odd) {
        QStringList notable;
        auto attempt = [&](double x, const QString &canon_) {
            const double size = std::max(std::fabs(quick(*f, x + 0.3, angle)), std::fabs(quick(*f, x - 0.3, angle)));
            if (std::fabs(quick(*f, x, angle)) <= 1e-9 * (std::isfinite(size) ? std::max(size, 1.0) : 1.0) && !known(x)) notable << canon_;
        };
        for (int i = -50; i <= 50; ++i) attempt(i, QStringLiteral("(%1)").arg(i));
        if (periodic)
            for (int i = -48; i <= 48; ++i)
                if (i || angle != Angle::Rad) // 0 is a whole number already
                    attempt(i * turn / 24, angle == Angle::Rad ? QStringLiteral("(%1*pi/12)").arg(i) : QStringLiteral("(%1*%2/24)").arg(i).arg(int(turn)));
        // True almost everywhere: a list of whole numbers would mislead.
        if (notable.size() <= 24)
            for (const QString &x : std::as_const(notable)) {
                const Value v = run(x, 500);
                if (!v.ok() || known(toDouble(v.re))) continue;
                const Value res = residual(x);
                if (res.ok() && res.re.zero() && res.im.zero()) { s.values.push_back(v); s.searched = true; }
            }
    }
    double px = grid[0], py = quick(*f, px, angle);
    for (int i = 1; i < grid.size() && s.values.size() < 50 && clock.left() > 0; ++i) {
        const double x = grid[i], y = quick(*f, x, angle);
        if (std::isfinite(py) && std::isfinite(y) && ((py < 0) != (y < 0))) {
            double a = px, b = x, fa = py;
            for (int j = 0; j < 200 && b - a > 0; ++j) {
                const double c = a + (b - a) / 2, fc = quick(*f, c, angle);
                if (c <= a || c >= b) break;
                if ((fc < 0) == (fa < 0)) { a = c; fa = fc; } else b = c;
            }
            const double size = std::max(std::fabs(py), std::fabs(y));
            if (!known(a) && std::fabs(quick(*f, a, angle)) <= 1e-6 * std::max(size, 1e-300)) {
                // Secant steps in high precision, from the double.
                QString x0 = QString::number(a, 'e', 16), x1 = QString::number(b == a ? std::nextafter(a, INFINITY) : b, 'e', 16);
                auto wrap = [](QString t) { t.replace(u'e', u'E'); return t.startsWith(u'-') ? QStringLiteral("(0-%1)").arg(t.mid(1)) : u'(' + t + u')'; };
                x0 = wrap(x0); x1 = wrap(x1);
                Value v;
                for (int j = 0; j < 8 && clock.left() > 0; ++j) {
                    const Value f0 = residual(x0), f1 = residual(x1);
                    if (!f0.ok() || !f1.ok()) break;
                    if (f1.re.zero() || (f1.re.exp < -45 && f1.im.zero())) { v = run(x1, 500); break; }
                    const Value nx = run(QStringLiteral("(%1-%2*(%1-%3)/(%2-%4))").arg(x1, canonDec(f1.re, 50), x0, canonDec(f0.re, 50)), std::max(1, clock.left()));
                    if (!nx.ok() || !nx.im.zero()) break;
                    x0 = x1;
                    x1 = canonDec(nx.re, 50);
                    v = nx;
                }
                if (v.ok() && v.re.exp < -30) { x1 = QStringLiteral("(0)"); v = run(x1, 500); } // noise around zero
                if (v.ok() && !v.canon.isEmpty() && !known(toDouble(v.re))) {
                    const Value res = residual(x1);
                    if (res.ok() && nearZero(res.re) && nearZero(res.im)) {
                        v.canon = x1;
                        // The last steps leave noise beyond the 30th digit.
                        if (v.re.digits.size() > 30) { v.re.digits.truncate(30); v.re.more = true; }
                        v.fraction.clear();
                        s.values.push_back(v);
                        s.searched = true;
                    }
                }
            }
        }
        px = x;
        py = y;
    }
    if (odd && !s.values.isEmpty()) s.searched = true;
    if (odd && s.values.isEmpty()) s.err = clock.left() <= 0 ? Err::Timeout : Err::NoResult;
    std::sort(s.values.begin(), s.values.end(), [](const Value &a, const Value &b) {
        if (a.im.zero() != b.im.zero()) return a.im.zero();
        const double p = toDouble(a.re), q = toDouble(b.re);
        return p != q ? p < q : toDouble(a.im) < toDouble(b.im);
    });
    return s;
}

// ---- text -------------------------------------------------------------------

namespace {
Dec rounded(Dec d, int max) // half away from zero
{
    if (d.digits.size() <= max) return d;
    const bool up = d.digits[max] >= '5';
    d.digits.truncate(max);
    if (up) {
        int i = max - 1;
        while (i >= 0 && d.digits[i] == '9') --i;
        if (i < 0) { d.digits = "1"; ++d.exp; }
        else { d.digits[i] = char(d.digits[i] + 1); d.digits.truncate(i + 1); }
    }
    while (d.digits.endsWith('0')) d.digits.chop(1);
    return d;
}

QString write(const Dec &full, const Format &f, bool pretty)
{
    if (full.zero()) return QStringLiteral("0");
    const bool whole = !full.more && full.exp >= full.digits.size();
    // Exact integers are shown whole while they fit.
    const bool allDigits = whole && full.exp <= 30 && f.notation == Format::Auto;
    const Dec d = allDigits ? full : rounded(full, f.digits);
    const QString digits = QString::fromLatin1(d.digits);
    const QString sign = d.neg ? (pretty ? QStringLiteral("−") : QStringLiteral("-")) : QString();
    const bool sci = f.notation != Format::Auto || (!allDigits && (d.exp > std::max(f.digits, 12) + 3 || d.exp < -5));
    if (sci) {
        int lead = 1;
        long e = d.exp - 1;
        if (f.notation == Format::Engineering) {
            const int over = int(((e % 3) + 3) % 3);
            lead += over;
            e -= over;
        }
        QString m = digits.leftJustified(lead, u'0');
        if (m.size() > lead) m.insert(lead, f.decimal);
        if (!e) return sign + m;
        if (!pretty) return sign + m + u'E' + QString::number(e);
        QString up = QString::number(std::labs(e));
        static const QString sup = QStringLiteral("⁰¹²³⁴⁵⁶⁷⁸⁹");
        for (QChar &c : up) c = sup[c.unicode() - u'0'];
        return sign + m + QStringLiteral("×10") + (e < 0 ? QStringLiteral("⁻") : QString()) + up;
    }
    QString whole_, rest;
    if (d.exp <= 0) {
        whole_ = QStringLiteral("0");
        rest = QString(int(-d.exp), u'0') + digits;
    } else {
        whole_ = digits.left(d.exp).leftJustified(int(d.exp), u'0');
        rest = digits.mid(d.exp);
    }
    if (pretty) whole_ = groupDigits(whole_, f.group);
    return sign + whole_ + (rest.isEmpty() ? QString() : f.decimal + rest);
}

QString both(const Value &v, const Format &f, bool pretty)
{
    if (!v.ok()) return {};
    if (v.im.zero()) return write(v.re, f, pretty);
    Dec im = v.im;
    im.neg = false;
    QString i = write(im, f, pretty);
    i = i == u"1" ? QStringLiteral("i") : i.contains(u'E') || i.contains(u'×') ? i + QStringLiteral("×i") : i + u'i';
    const QString minus = pretty ? QStringLiteral("−") : QStringLiteral("-");
    if (v.re.zero()) return (v.im.neg ? minus : QString()) + i;
    return pretty ? write(v.re, f, pretty) + (v.im.neg ? QStringLiteral(" − ") : QStringLiteral(" + ")) + i
                  : write(v.re, f, pretty) + (v.im.neg ? minus : QStringLiteral("+")) + i;
}
} // namespace

QString format(const Dec &d, const Format &f) { return write(d, f, true); }
QString format(const Value &v, const Format &f) { return both(v, f, true); }
QString plain(const Value &v, const Format &f) { return both(v, f, false); }

QString relocalize(QString t, QChar from, QChar to)
{
    if (from == u'.') t.replace(u',', u';');
    return from == to ? t : t.replace(from, to);
}

QString groupDigits(QString t, const QString &separator, int step)
{
    const int first = t.startsWith(u'-') ? 1 : 0;
    for (int i = int(t.size()) - step; i > first; i -= step) t.insert(i, separator);
    return t;
}

QString cleanPaste(QString t, QChar decimal)
{
    t = t.trimmed();
    if (t.startsWith(u'=')) t.remove(0, 1);
    // Spaces only go between digits (1 234 567): "2 3" elsewhere stays an error.
    static const QRegularExpression thousands(QStringLiteral("(?<=\\d)[\\s\\x{00a0}\\x{202f}\\x{2009}'’_](?=\\d{3}(?!\\d))"));
    t.remove(thousands);
    t.replace(QRegularExpression(QStringLiteral("[$€£¥\\r\\n\\t\\x{00a0}\\x{202f}\\x{2009}]")), QStringLiteral(" "));
    // Inside a function the comma may separate arguments: max(1,2).
    static const QRegularExpression call(QStringLiteral("[A-Za-z0-9]\\(")), points(QStringLiteral("\\d\\.(?!\\d{3}(?!\\d))\\d+"));
    if (t.contains(call) && t.contains(u',') && !t.contains(u';')) {
        if (decimal == u'.') t = relocalize(t, u'.', u'.');
        else if (t.contains(points)) t = relocalize(t, u'.', u',');
    }
    static const QRegularExpression num(QStringLiteral("\\d[\\d.,]*\\d|[.,]\\d+"));
    QString out;
    qsizetype from = 0;
    for (auto it = num.globalMatch(t); it.hasNext();) {
        const auto m = it.next();
        out += QStringView(t).mid(from, m.capturedStart() - from);
        from = m.capturedEnd();
        QString s = m.captured();
        const qsizetype dots = s.count(u'.'), commas = s.count(u',');
        // 1,234,567.8 or 1.234.567,8; "1,2,3" is a list, not a number.
        static const QRegularExpression sound(QStringLiteral("^(\\d{1,3}(,\\d{3})+(\\.\\d*)?|\\d{1,3}(\\.\\d{3})+(,\\d*)?|\\d*[.,]?\\d*)$"));
        if (!sound.match(s).hasMatch()) { out += s; continue; }
        QChar dec; // which one is the decimal separator in this number
        if (dots && commas) dec = s.lastIndexOf(u'.') > s.lastIndexOf(u',') ? u'.' : u',';
        else if (dots > 1 || commas > 1) dec = QChar(0);
        else if (dots || commas) {
            const QChar only = dots ? u'.' : u',';
            const qsizetype after = s.size() - s.indexOf(only) - 1, before = s.indexOf(only);
            // "1.234" is ambiguous: the user's own separators decide.
            const bool grouping = only != decimal && after == 3 && before >= 1 && before <= 3 && !s.startsWith(u'0');
            dec = grouping ? QChar(0) : only;
        }
        for (const QChar c : std::as_const(s)) {
            if (c == dec) out += decimal;
            else if (c != u'.' && c != u',') out += c;
        }
    }
    out += QStringView(t).mid(from);
    return out.simplified();
}

} // namespace calc
