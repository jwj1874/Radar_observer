#include <string.h>

#include "udp.h"

#ifdef USE_ARMPL
#include "armpl_udp.h"
#endif
#ifdef USE_FFTW
#include "fftw_udp.h"
#endif
#ifdef USE_NE10
#include "ne10_udp.h"
#endif

static int backend_matches(const char *backend, const char *name)
{
    return !backend || strcmp(backend, name) == 0;
}

Udp* udp_create(const char *backend, Socket *socket)
{
#ifdef USE_ARMPL
    if (backend_matches(backend, "armpl")) {
        return armpl_udp_create(socket);
    }
#endif
#ifdef USE_FFTW
    if (backend_matches(backend, "fftw")) {
        return fftw_udp_create(socket);
    }
#endif
#ifdef USE_NE10
    if (backend_matches(backend, "ne10")) {
        return ne10_udp_create(socket);
    }
#endif
    return NULL;
}
