/* A constant passed to a call and used again after it as an operand: it is
   kept in a callee-saved register (saved and restored) instead of loaded
   again. Issue 36's fix covers a constant used again as an argument. */
extern void w(unsigned k, unsigned n);
extern unsigned base;
extern unsigned r;

void save(void)
{
    w(0x5D2, 4);
    r = 0x5D2 + base;
}
