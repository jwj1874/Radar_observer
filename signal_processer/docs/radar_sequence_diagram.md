# radar_sequence_diagram

```mermaid
---
config:
  layout: elk
---
sequenceDiagram
    participant Main as Main
    participant Socket as Socket
    participant Radar as Radar
    participant SignalIO as signal_io:SignalIO
    participant PC as pc:PC
    participant MTI as mti:MTI
    participant MTD as mtd:MTD
    participant CFAR as cfar:CFAR
    participant Cluster as cluster:Cluster
    participant Udp as udp:Udp
    participant SendGraphData as send_graph_data:SendGraphData
    participant Report as report:Report

    Main->>Socket: udp_server_create(iq_port)
    Main->>Socket: udp_client_create(ip, target_port)
    Main->>Socket: tcp_client_create(ip, graph_port)

    Main->>Radar: radar_create(metadata, library, iq, target, graph)
        Radar->>SignalIO: signal_io_create(library, metadata, input, rxsigs, iq)
        loop per config
            Radar->>PC: pc_create(library, input, rxsig_pc)
            Radar->>MTI: mti_create(library, input, rxsig_mti)
            Radar->>MTD: mtd_create(library, input, result)
            Radar->>CFAR: cfar_create(library, algo, input, tr, td, gr, gd, pfa ,power_map, threshold_map, det_mask)
            Radar->>Cluster: cluster_create(library, input, rr, dr)
            Radar->>Report: report_create(library, input)
        end
        Radar->>Udp: udp_create(library, target)
        Radar->>SendGraphData: send_graph_data_create(library, proto, graph)

    loop while(1)
        Main->>Radar: radar_loop()
            Radar->>SignalIO: signal_io->ops->loop(input, rxsigs)
            Radar->>PC: pc->ops->loop(rxsigs[active], rxsig_pc, execution_time[0])
            Radar->>MTI: mti->ops->loop(rxsig_pc, rxsig_mti, execution_time[1])
            Radar->>MTD: mtd->ops->loop(rxsig_mti, result, execution_time[2])
            Radar->>CFAR: cfar->ops->loop(result, power_map, det_mask, threshold_map, execution_time[3])
            Radar->>Cluster: cluster->ops->loop(det_mask, power_map, data, MAX_TARGET_NUM, result, execution_time[4])
            Radar->>Udp: udp->ops->loop(DwellId, found, data, execution_time, Phi)
            Radar->>SendGraphData: send_graph_data->ops->loop(DwellId, num_fasttime_samples, num_pulses, rxsigs[active], rxsig_pc, power_map, threshold_map, det_mask)
            Radar->>Report: report->ops->loop(data, found, MAX_TARGET_NUM, DwellId, Phi)
    end

    Main->>Radar: radar_destroy()
        Radar->>SendGraphData: send_graph_data->ops->destroy()
        Radar->>Udp: udp->ops->destroy()
        loop per instance
            Radar->>Cluster: cluster->ops->destroy()
            Radar->>CFAR: cfar->ops->destroy(power_map, threshold_map, det_mask)
            Radar->>MTD: mtd->ops->destroy(result)
            Radar->>MTI: mti->ops->destroy(rxsig_mti)
            Radar->>PC: pc->ops->destroy(rxsig_pc)
            Radar->>Report: report->ops->destroy()
        end
        Radar->>SignalIO: signal_io->ops->destroy(input, rxsigs)
    Main->>Socket: graph->ops->destroy()
    Main->>Socket: target->ops->destroy()
    Main->>Socket: iq->ops->destroy()
```
