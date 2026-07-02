#include <string.h>

#include "cluster.h"

#ifdef USE_ARMPL
#include "armpl_cluster.h"
#include "armpl_clear_cluster.h"
#endif
#ifdef USE_FFTW
#include "fftw_cluster.h"
#endif
#ifdef USE_NE10
#include "ne10_cluster.h"
#endif

static int backend_matches(const char *backend, const char *name)
{
    return !backend || strcmp(backend, name) == 0;
}

Cluster* cluster_create(const char *backend, const input_t *input, const int rr, const int dr)
{
#ifdef USE_ARMPL
    if (backend_matches(backend, "armpl")) {
        return armpl_cluster_create(input, rr, dr);
    }
    if (backend_matches(backend, "armpl_clear")) {
        return armpl_clear_cluster_create(input, rr, dr);
    }
#endif
#ifdef USE_FFTW
    if (backend_matches(backend, "fftw")) {
        return fftw_cluster_create(input, rr, dr);
    }
#endif
#ifdef USE_NE10
    if (backend_matches(backend, "ne10")) {
        return ne10_cluster_create(input, rr, dr);
    }
#endif
    return NULL;
}
