#ifndef TEST_FRAMEWORK_H
#define TEST_FRAMEWORK_H

#include <stdio.h>
#include <float.h> 

#define EPS 0.00001

extern int g_pass;
extern int g_fail;

#define TEST_ASSERT(cond) \
    do { \
        if (cond) { \
            g_pass++; \
            fprintf(stdout, "  SUCCESS  %s:%d  %s\n", __FILE__, __LINE__, #cond); \
        } else { \
            fprintf(stderr, "  FAIL  %s:%d  %s\n", __FILE__, __LINE__, #cond); \
            g_fail++; \
        } \
    } while (0)

#define TEST_ASSERT_FOR(var, n, cond) \
    do { \
        int _ok = 1; \
        for (int var = 0; (var) < (n); (var)++) { \
            if (!(cond)) { _ok = 0; break; } \
        } \
        if (_ok) { \
            g_pass++; \
            fprintf(stdout, "  SUCCESS  %s:%d  %s\n", __FILE__, __LINE__, #cond); \
        } else { \
            fprintf(stderr, "  FAIL  %s:%d  %s\n", __FILE__, __LINE__, #cond); \
            g_fail++; \
        } \
    } while (0)

#endif /* TEST_FRAMEWORK_H */
