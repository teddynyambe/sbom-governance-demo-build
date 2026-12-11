/* libfastsum: a deliberately tiny C library, called from Python by the pysum tool. */
#ifndef FASTSUM_H
#define FASTSUM_H
#include <stddef.h>

double fastsum(const double *values, size_t count);   /* sum of the values */
const char *fastsum_version(void);                    /* the library's version */

#endif
