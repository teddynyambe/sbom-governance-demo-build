#include "fastsum.h"

#ifndef VERSION
#define VERSION "0.0.0"
#endif

double fastsum(const double *values, size_t count)
{
    double total = 0.0;
    for (size_t i = 0; i < count; i++)
        total += values[i];
    return total;
}

const char *fastsum_version(void)
{
    return VERSION;
}
