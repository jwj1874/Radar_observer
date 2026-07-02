#include <string.h>

#include "report.h"

#ifdef USE_ARMPL
#include "armpl_report.h"
#endif
#ifdef USE_FFTW
#include "fftw_report.h"
#endif
#ifdef USE_NE10
#include "ne10_report.h"
#endif

static int backend_matches(const char *backend, const char *name)
{
    return !backend || strcmp(backend, name) == 0;
}

Report* report_create(const char *backend, const input_t *input)
{
#ifdef USE_ARMPL
    if (backend_matches(backend, "armpl")) {
        return armpl_report_create(input);
    }
#endif
#ifdef USE_FFTW
    if (backend_matches(backend, "fftw")) {
        return fftw_report_create(input);
    }
#endif
#ifdef USE_NE10
    if (backend_matches(backend, "ne10")) {
        return ne10_report_create(input);
    }
#endif
    return NULL;
}
