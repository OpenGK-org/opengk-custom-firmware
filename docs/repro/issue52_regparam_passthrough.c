/* A callee-saved register parameter passed on unchanged: the caller saves and
   restores R8 around the call, and the tail call becomes CALLS + RETS. */
void g(unsigned r8 __attribute__((c166_regparam("R8")))) __asm__("G");
void h(void) __asm__("H");

void f(unsigned r8 __attribute__((c166_regparam("R8"))))
{
    h();
    g(r8);
}
