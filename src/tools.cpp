#include "tools.h"

#include <QFile>
#include <algorithm>

namespace calc {

std::optional<Q> toQ(const Value &v)
{
    if (!v.ok() || !v.im.zero()) return {};
    if (v.exact) return v.exact;
    if (v.re.zero()) return Q(0);
    if (std::labs(v.re.exp) > 100000) return {};
    mpz_class n(v.re.digits.toStdString(), 10), p;
    const long shift = v.re.exp - v.re.digits.size();
    mpz_ui_pow_ui(p.get_mpz_t(), 10, (unsigned long)std::labs(shift));
    Q q = shift >= 0 ? Q(n * p) : Q(n, p);
    q.canonicalize();
    return v.re.neg ? Q(-q) : q;
}

QString canonQ(const Q &q)
{
    return QStringLiteral("((%1)/(%2))").arg(QString::fromStdString(q.get_num().get_str()), QString::fromStdString(q.get_den().get_str()));
}
Value fromQ(const Q &q) { return evaluateCanon(canonQ(q)); }

Number1 readNumber(const QString &text, QChar decimal, Angle angle)
{
    const Value v = evaluate(text, decimal, angle);
    if (!v.ok()) return {{}, v.err};
    auto q = toQ(v);
    return {q, q ? Err::None : Err::Domain, !v.exact};
}

// ---- statistics ---------------------------------------------------------------

QVector<Stat> describe(QVector<Q> d)
{
    QVector<Stat> out;
    const long n = d.size();
    if (!n) return out;
    std::sort(d.begin(), d.end());
    Q sum = 0, squares = 0;
    for (const Q &x : std::as_const(d)) { sum += x; squares += x * x; }
    const Q mean = sum / n;
    const Q dev = squares - sum * sum / n; // exact, so it cannot lose digits
    auto quantile = [&](const Q &p) -> Q { // inclusive, as spreadsheets do
        const Q at = p * (n - 1);
        const long i = mpz_class(at.get_num() / at.get_den()).get_si();
        const Q frac = at - i;
        return i + 1 < n ? Q(d[i] + frac * (d[i + 1] - d[i])) : d[i];
    };
    auto root = [](const Q &q) { return evaluateCanon(QStringLiteral("sqrt(%1)").arg(canonQ(q))); };
    out.push_back({"Count", fromQ(n)});
    out.push_back({"Sum", fromQ(sum)});
    out.push_back({"Mean", fromQ(mean)});
    out.push_back({"Median", fromQ(quantile(Q(1, 2)))});
    // Mode: only when one value is the most repeated.
    long best = 0; int ties = 0; Q mode;
    for (long i = 0; i < n;) {
        long j = i;
        while (j < n && d[j] == d[i]) ++j;
        if (j - i > best) { best = j - i; mode = d[i]; ties = 1; } else if (j - i == best) ++ties;
        i = j;
    }
    if (ties == 1 && best > 1) out.push_back({"Most common", fromQ(mode)});
    if (n > 1) {
        out.push_back({"Standard deviation (sample)", root(dev / (n - 1))});
        out.push_back({"Standard deviation (population)", root(dev / n)});
        out.push_back({"Variance (sample)", fromQ(dev / (n - 1))});
        out.push_back({"Variance (population)", fromQ(dev / n)});
    }
    out.push_back({"Minimum", fromQ(d.first())});
    out.push_back({"First quartile", fromQ(quantile(Q(1, 4)))});
    out.push_back({"Third quartile", fromQ(quantile(Q(3, 4)))});
    out.push_back({"Maximum", fromQ(d.last())});
    out.push_back({"Range", fromQ(d.last() - d.first())});
    out.push_back({"Sum of squares", fromQ(squares)});
    return out;
}

Regression regress(const QVector<Q> &x, const QVector<Q> &y)
{
    Regression r;
    const long n = x.size();
    if (n < 2 || n != y.size()) return r;
    Q sx = 0, sy = 0, sxx = 0, syy = 0, sxy = 0;
    for (long i = 0; i < n; ++i) { sx += x[i]; sy += y[i]; sxx += x[i] * x[i]; syy += y[i] * y[i]; sxy += x[i] * y[i]; }
    const Q dx = n * sxx - sx * sx, dy = n * syy - sy * sy, dxy = n * sxy - sx * sy;
    if (dx == 0) return r;
    const Q m = dxy / dx;
    r.slope = fromQ(m);
    r.intercept = fromQ((sy - m * sx) / n);
    if (dy != 0) {
        r.r = evaluateCanon(QStringLiteral("%1/sqrt(%2)").arg(canonQ(dxy), canonQ(dx * dy)));
        r.r2 = fromQ(dxy * dxy / (dx * dy));
    } else {
        r.r.err = r.r2.err = Err::Domain;
    }
    r.ok = true;
    return r;
}

// ---- matrices -------------------------------------------------------------------

Q Matrix::tolerance() const
{
    if (!approximate) return 0;
    Q most = 0;
    for (const Q &q : v) most = std::max(most, Q(abs(q)));
    mpz_class p;
    mpz_ui_pow_ui(p.get_mpz_t(), 10, 40);
    return most / p;
}
static Matrix cleaned(Matrix m, const Q &tolerance)
{
    if (tolerance > 0) for (Q &q : m.v) if (abs(q) <= tolerance) q = 0;
    return m;
}

std::optional<Matrix> add(const Matrix &a, const Matrix &b, int sign)
{
    if (a.rows != b.rows || a.cols != b.cols) return {};
    Matrix m = a;
    m.approximate = a.approximate || b.approximate;
    const Q none = m.approximate ? Q(std::max(a.tolerance(), b.tolerance())) : Q(0);
    for (int i = 0; i < m.v.size(); ++i) m.v[i] += sign * b.v[i];
    return cleaned(m, none);
}
std::optional<Matrix> mul(const Matrix &a, const Matrix &b)
{
    if (a.cols != b.rows) return {};
    Matrix m(a.rows, b.cols);
    m.approximate = a.approximate || b.approximate;
    for (int r = 0; r < a.rows; ++r)
        for (int c = 0; c < b.cols; ++c)
            for (int k = 0; k < a.cols; ++k) m.at(r, c) += a.at(r, k) * b.at(k, c);
    if (!m.approximate) return m;
    Matrix x = a, y = b; // the largest products there can be
    x.approximate = y.approximate = true;
    mpz_class p;
    mpz_ui_pow_ui(p.get_mpz_t(), 10, 40);
    return cleaned(m, x.tolerance() * y.tolerance() * p);
}
Matrix transpose(const Matrix &a)
{
    Matrix m(a.cols, a.rows);
    m.approximate = a.approximate;
    for (int r = 0; r < a.rows; ++r)
        for (int c = 0; c < a.cols; ++c) m.at(c, r) = a.at(r, c);
    return m;
}
std::optional<Q> determinant(Matrix a)
{
    if (a.rows != a.cols || !a.rows) return {};
    const Q none = a.tolerance();
    Q det = 1;
    for (int c = 0; c < a.cols; ++c) {
        int p = c;
        while (p < a.rows && abs(a.at(p, c)) <= none) ++p;
        if (p == a.rows) return Q(0);
        if (p != c) { det = -det; for (int k = 0; k < a.cols; ++k) std::swap(a.at(p, k), a.at(c, k)); }
        det *= a.at(c, c);
        for (int r = c + 1; r < a.rows; ++r) {
            const Q f = a.at(r, c) / a.at(c, c);
            for (int k = c; k < a.cols; ++k) a.at(r, k) -= f * a.at(c, k);
        }
    }
    return det;
}
Matrix reduced(Matrix a, int *rank)
{
    const Q none = a.tolerance();
    int row = 0;
    for (int c = 0; c < a.cols && row < a.rows; ++c) {
        int p = row;
        while (p < a.rows && abs(a.at(p, c)) <= none) ++p;
        if (p == a.rows) continue;
        for (int k = 0; k < a.cols; ++k) std::swap(a.at(p, k), a.at(row, k));
        const Q lead = a.at(row, c);
        for (int k = 0; k < a.cols; ++k) a.at(row, k) /= lead;
        for (int r = 0; r < a.rows; ++r) {
            if (r == row) continue;
            const Q f = a.at(r, c);
            if (f != 0) for (int k = 0; k < a.cols; ++k) a.at(r, k) -= f * a.at(row, k);
        }
        ++row;
    }
    if (rank) *rank = row;
    return cleaned(a, none);
}
std::optional<Matrix> inverse(const Matrix &a)
{
    if (a.rows != a.cols || *determinant(a) == 0) return {};
    const int n = a.rows;
    Matrix w(n, 2 * n);
    w.approximate = a.approximate;
    for (int r = 0; r < n; ++r) {
        for (int c = 0; c < n; ++c) w.at(r, c) = a.at(r, c);
        w.at(r, n + r) = 1;
    }
    w = reduced(w);
    Matrix m(n, n);
    for (int r = 0; r < n; ++r)
        for (int c = 0; c < n; ++c) m.at(r, c) = w.at(r, n + c);
    return m;
}
Linear solveLinear(const Matrix &aug)
{
    const int n = aug.cols - 1;
    const Matrix m = reduced(aug);
    Linear s;
    int rank = 0;
    for (int r = 0; r < m.rows; ++r) {
        int lead = 0;
        while (lead <= n && m.at(r, lead) == 0) ++lead;
        if (lead == n) { s.kind = Linear::None; return s; } // 0 = 1
        if (lead < n) ++rank;
    }
    if (rank < n) { s.kind = Linear::Many; return s; }
    for (int r = 0; r < n; ++r) s.x.push_back(m.at(r, n));
    return s;
}

// ---- units ------------------------------------------------------------------------

const QVector<Unit> &units()
{
    static const QVector<Unit> list = [] {
        QVector<Unit> u;
        QFile f(QStringLiteral(":/units.tsv"));
        if (!f.open(QIODevice::ReadOnly)) return u;
        for (const QString &line : QString::fromUtf8(f.readAll()).split(u'\n')) {
            if (line.isEmpty() || line.startsWith(u'#')) continue;
            const QStringList c = line.split(u'\t');
            if (c.size() < 10) continue;
            Unit x{c[0], c[1], c[2], c[3], c.mid(4, 6)};
            x.inverse = x.factor.startsWith(u'~'); // distance per volume, against volume per distance
            if (x.inverse) x.factor.remove(0, 1);
            u.push_back(x);
        }
        return u;
    }();
    return list;
}

Value convert(const QString &v, const Unit &a, const Unit &b)
{
    const QString base = a.inverse ? QStringLiteral("((%1)/%2)").arg(a.factor, v)
                                   : QStringLiteral("(%1*(%2)+(%3))").arg(v, a.factor, a.offset);
    if (a.inverse || b.inverse) {
        const Value z = evaluateCanon(v);
        if (z.ok() && z.re.zero()) { Value e; e.err = Err::DivZero; return e; }
    }
    return evaluateCanon(b.inverse ? QStringLiteral("((%1)/%2)").arg(b.factor, base)
                                   : QStringLiteral("((%1-(%2))/(%3))").arg(base, b.offset, b.factor));
}

// ---- processor integers --------------------------------------------------------------

namespace {
struct BitsParser {
    const QString s;
    int base, bits;
    bool sign;
    int at = 0, depth = 0;
    Bits out;
    quint64 mask() const { return bits == 64 ? ~quint64(0) : (quint64(1) << bits) - 1; }
    qint64 extend(quint64 v) const
    {
        v &= mask();
        return bits < 64 && (v >> (bits - 1)) ? qint64(v | ~mask()) : qint64(v);
    }
    void fail(Err e) { if (out.err == Err::None) { out.err = e; out.pos = at; } }
    void skip() { while (at < s.size() && s[at].isSpace()) ++at; }
    bool eat(const char *t)
    {
        skip();
        const QLatin1String l(t);
        if (!QStringView(s).mid(at).startsWith(l, Qt::CaseInsensitive)) return false;
        if (QChar(l[0]).isLetter() && at + l.size() < s.size() && s[at + l.size()].isLetterOrNumber()) return false; // "and" is a word
        at += int(l.size());
        return true;
    }
    quint64 atom()
    {
        skip();
        if (++depth > 200) { fail(Err::TooBig); return 0; }
        struct G { int &d; ~G() { --d; } } g{depth};
        if (eat("~") || eat("not")) return ~atom() & mask();
        if (eat("-") || eat("−")) return (0 - atom()) & mask();
        if (eat("(")) {
            const quint64 v = orr();
            if (!eat(")") && at < s.size()) fail(Err::Syntax);
            return v;
        }
        int b = base;
        if (at + 1 < s.size() && s[at] == u'0') {
            const QChar p = s[at + 1].toLower();
            if (p == u'x') { b = 16; at += 2; }
            else if (p == u'o') { b = 8; at += 2; }
            else if (p == u'b' && base != 16) { b = 2; at += 2; }
        }
        const int from = at;
        quint64 v = 0;
        bool big = false;
        for (; at < s.size(); ++at) {
            const char16_t c = s[at].toLower().unicode();
            if (c == u'_') continue;
            const int d = c >= u'0' && c <= u'9' ? c - u'0' : c >= u'a' && c <= u'f' ? c - u'a' + 10 : 99;
            if (d >= b) break;
            if (v > (~quint64(0) - quint64(d)) / quint64(b)) big = true;
            v = v * quint64(b) + quint64(d);
        }
        if (at == from || (at < s.size() && s[at].isLetterOrNumber() && !QStringView(s).mid(at).startsWith(u"mod"))) { fail(Err::Syntax); return 0; }
        if (big || v > mask()) fail(Err::TooBig); // written wider than the chosen size
        return v;
    }
    quint64 product()
    {
        quint64 l = atom();
        for (;;) {
            if (eat("*") || eat("×")) l = (l * atom()) & mask();
            else {
                const bool rem = eat("%") || eat("mod");
                if (!rem && !eat("/") && !eat("÷")) return l;
                const quint64 r = atom();
                if (out.err != Err::None) return 0;
                if (!r) { fail(Err::DivZero); return 0; }
                if (sign) {
                    const qint64 a = extend(l), b = extend(r);
                    if (b == -1) l = rem ? 0 : (0 - l) & mask(); // the smallest number / -1 wraps
                    else l = quint64(rem ? a % b : a / b) & mask();
                } else l = rem ? l % r : l / r;
            }
        }
    }
    quint64 sum()
    {
        quint64 l = product();
        for (;;) {
            if (eat("+")) l = (l + product()) & mask();
            else if (eat("-") || eat("−")) l = (l - product()) & mask();
            else return l;
        }
    }
    quint64 shift()
    {
        quint64 l = sum();
        for (;;) {
            const bool left = eat("<<") || eat("shl");
            if (!left && !eat(">>") && !eat("shr")) return l;
            const quint64 n = sum();
            if (left) l = n >= quint64(bits) ? 0 : (l << n) & mask();
            else if (sign) l = quint64(extend(l) >> std::min<quint64>(n, 63)) & mask();
            else l = n >= quint64(bits) ? 0 : l >> n;
        }
    }
    quint64 andd() { quint64 l = shift(); while (eat("&") || eat("and")) l &= shift(); return l; }
    quint64 xorr() { quint64 l = andd(); while (eat("^") || eat("xor")) l ^= andd(); return l; }
    quint64 orr() { quint64 l = xorr(); while (eat("|") || eat("or")) l |= xorr(); return l; }
};
} // namespace

Bits bitsEval(const QString &text, int base, int bits, bool isSigned)
{
    BitsParser p{text, base, bits, isSigned, 0, 0, {}};
    if (text.trimmed().isEmpty()) { p.out.err = Err::Empty; return p.out; }
    p.out.value = p.orr();
    p.skip();
    if (p.at < text.size()) p.fail(Err::Syntax);
    return p.out;
}

QString bitsText(quint64 v, int base, int bits, bool isSigned)
{
    BitsParser p{{}, base, bits, isSigned, 0, 0, {}};
    v &= p.mask();
    if (base == 10) return isSigned ? QString::number(p.extend(v)) : QString::number(v);
    return QString::number(v, base).toUpper();
}

} // namespace calc
