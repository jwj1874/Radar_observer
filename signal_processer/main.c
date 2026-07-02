#include <stdio.h>
#include <stdlib.h>

#include "radar.h"
#include "udp_client.h"
#include "tcp_client.h"
#include "udp_server.h"

int main(int argc, char *argv[])
{
    int ret = 0;
    Radar radar = {0};
    Socket *iq = NULL;
    Socket *target = NULL;
    Socket *graph  = NULL;

    if (argc != 7) {
        fprintf(stderr, "Usage: ./radar_dsp metadata.csv library ip iq_port target_port graph_port\n");
        return 1;
    }

    printf("START RADAR DSP\n");

    iq = udp_server_create((int)strtol(argv[4], NULL, 10));
    if (!iq) {
        perror("iq");
        ret = -1;
        goto final;
    }

    target = udp_client_create(argv[3], (int)strtol(argv[5], NULL, 10));
    if (!target) {
        perror("target");
        ret = -1;
        goto final;
    }

    graph = tcp_client_create(argv[3], (int)strtol(argv[6], NULL, 10));
    if (!graph) {
        perror("graph");
        ret = -1;
        goto final;
    }

    ret = radar_create(&radar, argv[1], argv[2], iq, target, graph);
    if (ret < 0) {
        fprintf(stderr, "radar_constructor failed: %d\n", ret);
        goto final;
    }

    while (1) {
        ret = radar_loop(&radar);
        if (ret < 0) {
            fprintf(stderr, "radar_loop failed: %d\n", ret);
            break;
        }
    }

final:
    radar_destroy(&radar);
    if (graph) {
        graph->ops->destroy(graph);
    }
    if (target) {
        target->ops->destroy(target);
    }
    if (iq) {
        iq->ops->destroy(iq);
    }
    return (ret < 0) ? 1 : ret;
}
