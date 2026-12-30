#ifndef GENMAKEFILE_BMAKE_H
#define GENMAKEFILE_BMAKE_H

#include "genmakefile.h"

/* apply the compiler's defaults, remember those of the other Borland family */
int bmake_compiler_type(const char* compiler);

/* !if blocks for the variables which differ, taken out of vars */
void bmake_variables(stralloc* out);

/* the link command, in an !if block when the families differ */
void bmake_link_command(target* rule,
                        stralloc* cmd,
                        build_tool_t tool,
                        const char* quote,
                        char psa,
                        const char* sep);

/* print {srcdir}.c{objdir}.obj: rules, strip the recipes they replace */
void bmake_implicit_rules(buffer* out, char psm);

/* true when the makefile branches on $(BCC) */
int bmake_branching(void);

#endif /* defined(GENMAKEFILE_BMAKE_H) */
