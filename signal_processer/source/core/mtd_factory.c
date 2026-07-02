#include <string.h>

#include "mtd.h"

#ifdef USE_ARMPL
#include "armpl_mtd.h"
#include "armpl_serial_mtd.h"
#include "armpl_loop_mtd.h"
#endif
#ifdef USE_FFTW
#include "fftw_mtd.h"
#include "fftw_serial_mtd.h"
#endif
#ifdef USE_NE10
#include "ne10_mtd.h"
#include "ne10_serial_mtd.h"
#endif

static int backend_matches(const char *backend, const char *name)
{
    return !backend || strcmp(backend, name) == 0;
}

MTD* mtd_create(const char *backend, const input_t *input, mtd_result_t *result)
{
#ifdef USE_ARMPL
    if (backend_matches(backend, "armpl")) {
        return armpl_mtd_create(input, result);
    }
    if (backend_matches(backend, "armpl_serial")) {
        return armpl_serial_mtd_create(input, result);
    }
    if (backend_matches(backend, "armpl_loop")) {
        return armpl_loop_mtd_create(input, result);
    }
#endif
#ifdef USE_FFTW
    if (backend_matches(backend, "fftw")) {
        return fftw_mtd_create(input, result);
    }
    if (backend_matches(backend, "fftw_serial")) {
        return fftw_serial_mtd_create(input, result);
    }
#endif
#ifdef USE_NE10
    if (backend_matches(backend, "ne10")) {
        return ne10_mtd_create(input, result);
    }
    if (backend_matches(backend, "ne10_serial")) {
        return ne10_serial_mtd_create(input, result);
    }
#endif
    return NULL;
}
