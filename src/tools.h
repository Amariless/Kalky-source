// Everything that is not typing an expression: data sets, matrices, units,
// processor integers. All of it in exact fractions until the last step.
#pragma once
#include "engine.h"

namespace calc {

using Q = mpq_class;

// The exact value of a result (60 certain digits when it is irrational).
std::optional<Q> toQ(const Value &v);
Value fromQ(const Q &q);
QString canonQ(const Q &q);

struct Number1 { std::optional<Q> q; Err err = Err::None; bool approximate = false; };
// A cell or field: any expression the calculator accepts, with a real value.
Number1 readNumber(const QString &text, QChar decimal, Angle angle = Angle::Rad);

struct Stat { const char *name; Value value; };
QVector<Stat> describe(QVector<Q> data);
struct Regression { bool ok = false; Value slope, intercept, r, r2; };
Regression regress(const QVector<Q> &x, const QVector<Q> &y);

struct Matrix {
    int rows = 0, cols = 0;
    QVector<Q> v;
    // With √2 or π in a cell only its first digits are known: anything this
    // small next to the cells is zero.
    bool approximate = false;
    Q tolerance() const;
    Matrix() = default;
    Matrix(int r, int c) : rows(r), cols(c), v(r * c) {}
    Q &at(int r, int c) { return v[r * cols + c]; }
    const Q &at(int r, int c) const { return v[r * cols + c]; }
};
std::optional<Matrix> add(const Matrix &a, const Matrix &b, int sign = 1);
std::optional<Matrix> mul(const Matrix &a, const Matrix &b);
Matrix transpose(const Matrix &a);
std::optional<Q> determinant(Matrix a);
std::optional<Matrix> inverse(const Matrix &a);
Matrix reduced(Matrix a, int *rank = nullptr); // reduced row echelon form
struct Linear { enum { One, None, Many } kind = One; QVector<Q> x; };
Linear solveLinear(const Matrix &augmented);

struct Unit { QString category, symbol, factor, offset; QStringList names; bool inverse = false; };
const QVector<Unit> &units(); // resources/units.tsv, in its order
Value convert(const QString &canon, const Unit &from, const Unit &to);

// Integers as a processor sees them: `bits` wide, wrapping around.
struct Bits { Err err = Err::None; int pos = 0; quint64 value = 0; };
Bits bitsEval(const QString &text, int base, int bits, bool isSigned);
QString bitsText(quint64 v, int base, int bits, bool isSigned);

} // namespace calc
