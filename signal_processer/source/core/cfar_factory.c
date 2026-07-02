#include <string.h>

#include "cfar.h"

#ifdef USE_ARMPL
#include "armpl_cfar.h"
#include "armpl_1d_cfar.h"
#include "armpl_naive_cfar.h"
#include "armpl_sat_cfar.h"
#endif
#ifdef USE_FFTW
#include "fftw_cfar.h"
#include "fftw_1d_cfar.h"
#endif
#ifdef USE_NE10
#include "ne10_cfar.h"
#include "ne10_1d_cfar.h"
#endif

static int option_matches(const char *option, const char *name)
{
    return !option || strcmp(option, name) == 0;
}

CFAR* cfar_create(const char *backend,
                  const char *algo,
                  const input_t *input,
                  int tr,
                  int td,
                  int gr,
                  int gd,
                  float pfa,
                  float **power_map,
                  float **threshold_map,
                  int **det_mask)
{
#ifdef USE_ARMPL
    if (option_matches(backend, "armpl")) {
        if (option_matches(algo, "cfar")) {
            return armpl_cfar_create(input, tr, td, gr, gd, pfa,
                                     power_map, threshold_map, det_mask);
        }
        if (option_matches(algo, "1d_cfar")) {
            return armpl_1d_cfar_create(input, tr, gr, pfa,
                                        power_map, threshold_map, det_mask);
        }
        if (option_matches(algo, "naive_cfar")) {
            return armpl_naive_cfar_create(input, tr, td, gr, gd, pfa,
                                           power_map, threshold_map, det_mask);
        }
        if (option_matches(algo, "sat_cfar")) {
            return armpl_sat_cfar_create(input, tr, td, gr, gd, pfa,
                                         power_map, threshold_map, det_mask);
        }
    }
#endif
#ifdef USE_FFTW
    if (option_matches(backend, "fftw")) {
        if (option_matches(algo, "cfar")) {
            return fftw_cfar_create(input, tr, td, gr, gd, pfa,
                                    power_map, threshold_map, det_mask);
        }
        if (option_matches(algo, "1d_cfar")) {
            return fftw_1d_cfar_create(input, tr, gr, pfa,
                                       power_map, threshold_map, det_mask);
        }
    }
#endif
#ifdef USE_NE10
    if (option_matches(backend, "ne10")) {
        if (option_matches(algo, "cfar")) {
            return ne10_cfar_create(input, tr, td, gr, gd, pfa,
                                    power_map, threshold_map, det_mask);
        }
        if (option_matches(algo, "1d_cfar")) {
            return ne10_1d_cfar_create(input, tr, gr, pfa,
                                       power_map, threshold_map, det_mask);
        }
    }
#endif
    return NULL;
}
