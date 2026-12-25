# Product

<!-- impeccable:product-schema 1 -->

## Platform

adaptive

Desktop application. Linux first, on as many distributions as possible; Windows later. (The schema has no desktop value: the iOS and Android guides do not apply.)

## Stack

C++20, Qt 6 Widgets (6.2 or newer) and libqalculate, linked in statically. Measurements and reasons in `docs/DECISIONES.md`.

## Users

People who need a calculator on their computer: quick sums most of the time, and now and then a conversion, a loan, a standard deviation or a graph. The first user replaces KCalc with it.

## Product Purpose

A complete calculator that stays calm. It opens as a simple one, and everything an advanced calculator offers is one step away. It succeeds when nobody needs a second calculator or a web page, and when nobody has to doubt a result.

## Capabilities and Constraints

- Whole expressions with a live result; keys and keyboard do the same.
- Separate modes: Basic, Scientific, Statistics, Number bases, Converter (with currencies), Graphs, Equations, Matrices, Money (tip, discount, tax, loan, interest) and Dates. Constants live next to the scientific keys.
- History and last mode are remembered on this computer until deleted.
- Number separators follow the system region and can be changed.
- Interface in Spanish, English, Portuguese, French, German and Italian.
- Exact arithmetic: 0.1 + 0.2 is 0.3, and 1 ÷ 3 × 3 is 1.
- The network is used only for exchange rates and the update notice.
- GPL-3.0-or-later.

## Brand Commitments

The name is Kalky. Sober and native by default, with optional looks that resemble real objects.

## Product Principles

1. A wrong result is the worst possible failure. Say "I can't" rather than guess.
2. Simple first, complete one step away.
3. Everything works from the keyboard.
4. What was calculated is never lost, and is easy to take elsewhere.
5. Light enough for a modest laptop.

## Accessibility & Inclusion

Text contrast of at least 4.5:1 in every look, visible keyboard focus, accessible names on every key, and no meaning carried by colour alone.
