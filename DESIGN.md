# Kalky design

## Idea

The number is the interface. The display is a quiet sheet where the expression and its result live; the keys sit below as one continuous block. Refused: grids of floating rounded cards, neon on black, orange operator columns borrowed from phones.

## Structure

- Title bar (own, 40 px): mode button on the left (name, arrow, and icon when it fits); history, menu, minimize, maximize and close on the right. Close turns red under the pointer. The empty space moves the window, a double click maximizes it, and the edges resize it. A 1 px line with 10 px round corners closes the window, except maximized. Messages use the same frame.
- Display: right-aligned. Expression in the regular size, result large. The live result is dimmed until Enter commits it.
- Keypad: fills the rest. Digits are the lightest surface, operators one step darker, `=` is the only accent-filled key.
- History: a side panel when the window is at least 720 px wide; otherwise it covers the keypad.
- Tool pages (converter, statistics...) share one form layout: inputs above, results below, each result copyable.

## Type

The system interface font everywhere, with tabular figures. Sizes: 12 secondary, 14 body, 20 expression, 40 result (shrinks to 20 before it scrolls). Physical looks use DSEG for the display only.

## Colour

Neutrals plus one accent. Themes: System, Light, Dark, System colours (the desktop's own palette). The accent marks `=`, selection and focus, nothing else.

| Role | Light | Dark |
|---|---|---|
| window | #F3F4F6 | #1D1F23 |
| display | #FCFCFD | #16181B |
| key | #FFFFFF | #2C2F35 |
| key, operator | #E6E8EC | #24272C |
| text | #1B1D21 | #ECEEF1 |
| secondary text | #5A606B | #A2A9B5 |
| accent | #1F6F5C | #6CC3AB |
| error | #B3261E | #FF9A8F |

## Looks

A look changes materials, never position or behaviour.

- **Native:** flat keys, 1 px gaps grouped as a block, 8 px outer corners.
- **Desk:** matt black body, round convex keys, brown operators, a red clear, one yellow equals.
- **Pocket 80s:** brushed blue-grey body, grey-green liquid crystal, small rectangular keys with a bevel.
- **Fluorescent:** warm ivory body, dark window with blue-green digits, tall sloped keys, one orange equals.

## Motion

Keys sink at once and return in 90 ms. The committed result rises from the live line in 140 ms. Panels take 160 ms, ease-out. Nothing moves when the system asks for reduced motion.

## States

Hover lightens a key, press sinks it, focus draws a 2 px accent ring inside it. Errors appear in the result line in plain words, and never erase the expression.
