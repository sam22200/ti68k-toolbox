// The package checks (pack_format.h) as a position-independent image, the second one of ffload
// (tools/loading.py): fftstory runs them from its stack between two programs, so a battle's heap
// does not hold their 1.3 KB. bad: the whole preflight; else p/n, the chapter's manifest again.
#include "pack_format.h"
__attribute__((__stkparm__)) unsigned short pack_check(FpRead read,char *bad,const unsigned char *p,unsigned short n)
{ return bad?fp_preflight(read,bad):fp_size(p,n,0); }
