/*
 * Bit helpers shared by the C modules: BIT(n), the word with bit n set, and
 * TST(w, n), whether bit n of w is set. Flag bits are written with _putbit
 * (one BSET/BCLR), not through these.
 */
#ifndef BITS_H
#define BITS_H

#define BIT(n) (1U << (n))
#define TST(w, n) (((w) & BIT(n)) != 0)

/* A flag by its name: a zone_syms.inc symbol with mask= in its annotation, as a bit of
   its bit-addressable word (zone_syms.h gives name__word and name__bit). Each expands to
   the word-and-number form it replaces, so the code is the same:
   FLAG(lv_tps_plaus_err) is TST(lv_cam_err, 1). */
#define FLAG(m)        TST(m##__word, m##__bit)
#define GETFLAG(m)     _getbit(m##__word, m##__bit)
#define PUTFLAG(v, m)  _putbit((v), m##__word, m##__bit)

#endif
