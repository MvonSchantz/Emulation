#ifndef __3DFX_H__
#define __3DFX_H__


typedef unsigned char   FxU8;
typedef signed   char   FxI8;
typedef unsigned short  FxU16;
typedef signed   short  FxI16;
typedef signed   long   FxI32;
typedef unsigned long   FxU32;
typedef int             FxBool;
typedef float           FxFloat;
typedef double          FxDouble;

typedef unsigned long                FxColor_t;
typedef struct { float r, g, b, a; } FxColor4;

#define FXTRUE    1
#define FXFALSE   0

#define FXUNUSED( a ) ((void)(a))
#define FXBIT( i )    ( 1L << (i) )

#define FX_ENTRY extern
#define FX_CALL  __stdcall

#endif
