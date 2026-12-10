/*
 * Bit helpers shared by the C modules: BIT(n), the word with bit n set, and
 * TST(w, n), whether bit n of w is set. Flag bits are written with _putbit
 * (one BSET/BCLR), not through these.
 */
#ifndef BITS_H
#define BITS_H

#define BIT(n) (1U << (n))
#define TST(w, n) (((w) & BIT(n)) != 0)

#endif
