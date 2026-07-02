#include <string.h>

#include "signal_io.h"

#ifdef USE_ARMPL
#include "armpl_signal_io.h"
#endif
#ifdef USE_FFTW
#include "fftw_signal_io.h"
#endif
#ifdef USE_NE10
#include "ne10_signal_io.h"
#endif

static int backend_matches(const char *backend, const char *name)
{
    return !backend || strcmp(backend, name) == 0;
}

SignalIO* signal_io_create(const char *backend,
                           const char *metadata_csv,
                           input_t *out,
                           void **rxsig,
                           Socket *socket)
{
#ifdef USE_ARMPL
    if (backend_matches(backend, "armpl")) {
        return armpl_signal_io_create(metadata_csv, out, rxsig, socket);
    }
#endif
#ifdef USE_FFTW
    if (backend_matches(backend, "fftw")) {
        return fftw_signal_io_create(metadata_csv, out, rxsig, socket);
    }
#endif
#ifdef USE_NE10
    if (backend_matches(backend, "ne10")) {
        return ne10_signal_io_create(metadata_csv, out, rxsig, socket);
    }
#endif
    return NULL;
}
