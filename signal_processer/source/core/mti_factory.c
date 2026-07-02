#include <string.h>

#include "mti.h"

#ifdef USE_ARMPL
#include "armpl_mti.h"
#include "armpl_clear_mti.h"
#endif
#ifdef USE_FFTW
#include "fftw_mti.h"
#endif
#ifdef USE_NE10
#include "ne10_mti.h"
#endif

static int backend_matches(const char *backend, const char *name)
{
    return !backend || strcmp(backend, name) == 0;
}

MTI* mti_create(const char *backend, const input_t *input, int o, void **rxsig_mti)
{
#ifdef USE_ARMPL
    if (backend_matches(backend, "armpl")) {
        return armpl_mti_create(input, o, rxsig_mti);
    }
    if (backend_matches(backend, "armpl_clear")) {
        return armpl_clear_mti_create(input, o, rxsig_mti);
    }
#endif
#ifdef USE_FFTW
    if (backend_matches(backend, "fftw")) {
        return fftw_mti_create(input, o, rxsig_mti);
    }
#endif
#ifdef USE_NE10
    if (backend_matches(backend, "ne10")) {
        return ne10_mti_create(input, o, rxsig_mti);
    }
#endif
    return NULL;
}
