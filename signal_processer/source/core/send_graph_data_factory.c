#include <string.h>

#include "send_graph_data.h"

#ifdef USE_ARMPL
#include "armpl_tcp_send_graph_data.h"
#include "armpl_udp_send_graph_data.h"
#endif
#ifdef USE_FFTW
#include "fftw_tcp_send_graph_data.h"
#include "fftw_udp_send_graph_data.h"
#endif
#ifdef USE_NE10
#include "ne10_tcp_send_graph_data.h"
#include "ne10_udp_send_graph_data.h"
#endif

static int option_matches(const char *option, const char *name)
{
    return !option || strcmp(option, name) == 0;
}

SendGraphData* send_graph_data_create(const char *backend, const char *proto, Socket *socket)
{
#ifdef USE_ARMPL
    if (option_matches(backend, "armpl")) {
        if (option_matches(proto, "tcp")) {
            return armpl_tcp_send_graph_data_create(socket);
        }
        if (option_matches(proto, "udp")) {
            return armpl_udp_send_graph_data_create(socket);
        }
    }
#endif
#ifdef USE_FFTW
    if (option_matches(backend, "fftw")) {
        if (option_matches(proto, "tcp")) {
            return fftw_tcp_send_graph_data_create(socket);
        }
        if (option_matches(proto, "udp")) {
            return fftw_udp_send_graph_data_create(socket);
        }
    }
#endif
#ifdef USE_NE10
    if (option_matches(backend, "ne10")) {
        if (option_matches(proto, "tcp")) {
            return ne10_tcp_send_graph_data_create(socket);
        }
        if (option_matches(proto, "udp")) {
            return ne10_udp_send_graph_data_create(socket);
        }
    }
#endif
    return NULL;
}
