/* The Formulae pages' templates and Casio codes (dblearn.c, tools/sheets.c) */
#pragma once
/* in the rows: a template, then each box's contents ended by N (the next box, or out of it) */
#define F   "\x01"          /* fraction: top N bottom N */
#define N   "\x02"
#define R   "\x03"          /* square root */
#define P   "\x04"          /* power */
#define AB  "\x05"          /* |...| */
#define LG  "\x06"          /* log with a base: base N argument N */
#define IG  "\x07"          /* integral: what N lower N upper N (it draws its dx) */
#define M   "-"             /* minus */
#define NG  "\x87"          /* a negative sign (Casio's (-)) */
#define SQ  P "2" N
#define TH  "\xe6\x47"
#define PI  "\xe6\x4f"
#define MU  "\xe6\x4b"
#define SG  "\xe6\x51"
#define SUM "\xe5\x51"
#define XB  "\xc2"
#define DOTS "\xe5\x94"
#define PM  "\xe5\xbe"
#define MP  "\xe5\xbf"
#define EQV "\xe6\xb2"
#define APX "\xe6\xb1"
#define IN_ "\xe6\xbd"
#define TO  "\xe6\x91"
#define IFF "\xe6\xd6"
#define CUP "\xe6\xc3"
#define CAP "\xe6\xc4"
#define INF "\x7f\x53"
#define INT "\xe6\xbb"
#define NE  "\x11"
#define LE  "\x10"
#define GE  "\x12"
#define TM  "\xa9"
#define DV  "\xb9"
#define DEG "\x9c"
#define S0  "\xe5\xd0"
#define S1  "\xe5\xd1"
#define S2  "\xe5\xd2"
#define S3  "\xe5\xd3"
#define SN  "\xe5\xde"
#define SPL "\xe5\xdb"
#define SMI "\xe5\xdc"
#define HALF F "1" N "2" N
