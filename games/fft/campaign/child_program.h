#ifndef FFT_CHILD_PROGRAM_H
#define FFT_CHILD_PROGRAM_H
// A chapter program run from another one, on the TI (tigcclib.h first): fftstory runs its
// steps with it, fftdep the pre-battle Formation (fftmng) between two deployments.
static short chapter(const char *command)
{
    HANDLE h;short result;
    push_parse_text(command);h=HS_popEStack();
    NG_execute(h,0);HeapFree(h);
    result=GetArgType(top_estack)==POSINT_TAG ? GetIntArg(top_estack):0;
    return result;
}
/* AMS runs an archived child from a RAM copy (twin) and keeps it until HOME's event loop
   regains control, i.e. until the supervisor exits: each child would retain ~1 KB for the
   rest of the chapter, enough to starve the battle's allocations. Free it on return,
   as the event loop would (SymFindPtr on the full name first, as SymDelTwin requires). */
static void release_twin(const char *name)
{
    char sym[16];unsigned short n=(unsigned short)strlen(name);SYM_ENTRY *e;
    sym[0]=0;memcpy(sym+1,"main\\",5);memcpy(sym+6,name,n+1);
    e=SymFindPtr(sym+n+6,0);
    if(e&&e->flags.bits.twin&&!e->flags.bits.hidden)SymDelTwin(e);
}
#endif
