#include <string.h>

#include "pc.h"

#ifdef USE_ARMPL
#include "armpl_pc.h"
#include "armpl_serial_pc.h"
#include "armpl_loop_pc.h"
#include "armpl_omp_loop_pc.h"
#endif
#ifdef USE_FFTW
#include "fftw_pc.h"
#include "fftw_serial_pc.h"
#endif
#ifdef USE_NE10
#include "ne10_pc.h"
#include "ne10_serial_pc.h"
#endif

static int backend_matches(const char *backend, const char *name)
{
    return !backend || strcmp(backend, name) == 0;
}

PC* pc_create(const char *backend, const input_t *input, void **rxsig_pc)
{
#ifdef USE_ARMPL
    if (backend_matches(backend, "armpl")) {
        return armpl_pc_create(input, rxsig_pc);
    }
    if (backend_matches(backend, "armpl_serial")) {
        return armpl_serial_pc_create(input, rxsig_pc);
    }
    if (backend_matches(backend, "armpl_loop")) {
        return armpl_loop_pc_create(input, rxsig_pc);
    }
    if (backend_matches(backend, "armpl_omp_loop")) {
        return armpl_omp_loop_pc_create(input, rxsig_pc);
    }
#endif
#ifdef USE_FFTW
    if (backend_matches(backend, "fftw")) {
        return fftw_pc_create(input, rxsig_pc);
    }
    if (backend_matches(backend, "fftw_serial")) {
        return fftw_serial_pc_create(input, rxsig_pc);
    }
#endif
#ifdef USE_NE10
    if (backend_matches(backend, "ne10")) {
        return ne10_pc_create(input, rxsig_pc);
    }
    if (backend_matches(backend, "ne10_serial")) {
        return ne10_serial_pc_create(input, rxsig_pc);
    }
#endif
    return NULL;
}
