#ifndef MSS_DEBUG_H
#define MSS_DEBUG_H

#include "mss.h"


extern char indentspace[16];

extern char indentdot[33];

#define START  if (AIL_indent++, (AIL_debug && \
                  ((AIL_indent == 1) || AIL_sys_debug) && \
                  (!AIL_low_background() && AIL_time_write())))

#define RESULT if (AIL_debug && ((AIL_indent == 1) || AIL_sys_debug) && (!AIL_low_background()))

#define END    AIL_indent--

#define INDENT AIL_fprintf(AIL_debugfile, "%s%s", (char *)indentspace, (char *)&indentdot[33 - AIL_indent]);

void outresint(U32 val);
void outreshex(U32 val);

#endif
