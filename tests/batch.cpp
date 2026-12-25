// Reads "mode<TAB>expression" lines and prints the engine's answer with 30
// digits, for tests/reference.py to compare with an independent library.
#include "../src/tools.h"
#include <QTextStream>
#include <cstdio>
using namespace calc;
int main()
{
    QTextStream in(stdin), out(stdout);
    in.setEncoding(QStringConverter::Utf8);
    out.setEncoding(QStringConverter::Utf8);
    Format f;
    f.digits = 30;
    QString line;
    while (in.readLineInto(&line)) {
        const QString mode = line.section(u'\t', 0, 0), e = line.section(u'\t', 1);
        const Angle a = mode.startsWith(u"deg") ? Angle::Deg : mode.startsWith(u"grad") ? Angle::Grad : Angle::Rad;
        auto cells = [&](const QString &t) {
            const QStringList rows = t.split(u'|');
            Matrix m(int(rows.size()), int(rows[0].split(u' ').size()));
            for (int r = 0; r < m.rows; ++r)
                for (int c = 0; c < m.cols; ++c) { const Number1 n = readNumber(rows[r].split(u' ')[c], u'.'); m.at(r, c) = *n.q; m.approximate |= n.approximate; }
            return m;
        };
        auto show = [&](const QVector<Q> &v) { for (const Q &q : v) out << QString::fromStdString(q.get_str()) << ' '; };
        if (mode == u"stats") {
            for (const Stat &s : describe(cells(e).v)) out << s.name << '=' << plain(s.value, f) << ';';
            out << '\n';
        } else if (mode == u"regress") {
            const Matrix m = cells(e);
            const Regression r = regress(m.v.mid(0, m.cols), m.v.mid(m.cols));
            out << plain(r.slope, f) << ' ' << plain(r.intercept, f) << ' ' << plain(r.r, f) << '\n';
        } else if (mode == u"matrix") { // determinant, inverse, A·A, rank
            const Matrix m = cells(e);
            show({*determinant(m)});
            out << '/';
            if (const auto i = inverse(m)) show(i->v);
            int rank = 0;
            reduced(m, &rank);
            out << '/';
            show(mul(m, m)->v);
            out << '/' << rank << '\n';
        } else if (mode == u"linear") {
            const Linear l = solveLinear(cells(e));
            if (l.kind == Linear::One) show(l.x);
            out << int(l.kind) << '\n';
        } else if (mode == u"unit") { // category, from, to, value
            const QStringList p = e.split(u'\t');
            const Unit *a = nullptr, *b = nullptr;
            for (const Unit &u : units()) {
                if (u.category == p[0] && u.symbol == p[1]) a = &u;
                if (u.category == p[0] && u.symbol == p[2]) b = &u;
            }
            out << plain(convert(u'(' + p[3] + u')', *a, *b), f) << '\n';
        } else if (mode.startsWith(u"bits")) { // bits, width, s or u, base
            const QStringList p = mode.split(u' ');
            const Bits b = bitsEval(e, p[3].toInt(), p[1].toInt(), p[2] == u"s");
            out << (b.err == Err::None ? bitsText(b.value, 10, p[1].toInt(), p[2] == u"s") : QStringLiteral("ERR%1").arg(int(b.err))) << '\n';
        } else if (mode.startsWith(u"solve")) {
            const Solutions s = solve(e, u'.', a);
            if (s.err != Err::None) out << "ERR" << int(s.err);
            else if (s.always) out << "ALWAYS";
            else for (const Value &v : s.values) out << plain(v, f) << ' ';
            out << (s.searched ? "~\n" : "\n");
        } else {
            const Value v = evaluate(e, u'.', a);
            out << (v.ok() ? plain(v, f) : QStringLiteral("ERR%1").arg(int(v.err))) << '\n';
        }
        out.flush();
    }
}
