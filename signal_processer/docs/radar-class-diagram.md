# Radar Class Diagram

```mermaid
---
config:
  layout: elk
---
classDiagram
    direction TB

    class Radar {
        +radar_create()
        +radar_loop()
        +radar_destroy()
    }

    class RadarInstance {
        +rxsig_pc
        +rxsig_mti
        +power_map
        +threshold_map
        +det_mask
        +result
    }

    class SignalIO {
        <<interface>>
        +loop()
        +destroy()
    }
    class PC {
        <<interface>>
        +loop()
        +destroy()
    }
    class MTI {
        <<interface>>
        +loop()
        +destroy()
    }
    class MTD {
        <<interface>>
        +loop()
        +destroy()
    }
    class CFAR {
        <<interface>>
        +loop()
        +destroy()
    }
    class Cluster {
        <<interface>>
        +loop()
        +destroy()
    }
    class Udp {
        <<interface>>
        +loop()
        +destroy()
    }
    class SendGraphData {
        <<interface>>
        +loop()
        +destroy()
    }
    class Report {
        <<interface>>
        +loop()
        +destroy()
    }
    class Socket {
        <<interface>>
        +destroy()
    }

    class ArmplSignalIO {
        +armpl_signal_io_create()
    }
    class FftwSignalIO {
        +fftw_signal_io_create()
    }
    class Ne10SignalIO {
        +ne10_signal_io_create()
    }

    class ArmplPC {
        +armpl_pc_create()
    }
    class FftwPC {
        +fftw_pc_create()
    }
    class Ne10PC {
        +ne10_pc_create()
    }

    class ArmplMTI {
        +armpl_mti_create()
    }
    class FftwMTI {
        +fftw_mti_create()
    }
    class Ne10MTI {
        +ne10_mti_create()
    }

    class ArmplMTD {
        +armpl_mtd_create()
    }
    class FftwMTD {
        +fftw_mtd_create()
    }
    class Ne10MTD {
        +ne10_mtd_create()
    }

    class ArmplCFAR {
        +armpl_cfar_create()
    }
    class Armpl1DCFAR {
        +armpl_1d_cfar_create()
    }
    class FftwCFAR {
        +fftw_cfar_create()
    }
    class Fftw1DCFAR {
        +fftw_1d_cfar_create()
    }
    class Ne10CFAR {
        +ne10_cfar_create()
    }
    class Ne101DCFAR {
        +ne10_1d_cfar_create()
    }

    class ArmplCluster {
        +armpl_cluster_create()
    }
    class FftwCluster {
        +fftw_cluster_create()
    }
    class Ne10Cluster {
        +ne10_cluster_create()
    }

    class ArmplUdp {
        +armpl_udp_create()
    }
    class FftwUdp {
        +fftw_udp_create()
    }
    class Ne10Udp {
        +ne10_udp_create()
    }

    class ArmplTcpSendGraphData {
        +armpl_tcp_send_graph_data_create()
    }
    class ArmplUdpSendGraphData {
        +armpl_udp_send_graph_data_create()
    }
    class FftwTcpSendGraphData {
        +fftw_tcp_send_graph_data_create()
    }
    class FftwUdpSendGraphData {
        +fftw_udp_send_graph_data_create()
    }
    class Ne10TcpSendGraphData {
        +ne10_tcp_send_graph_data_create()
    }
    class Ne10UdpSendGraphData {
        +ne10_udp_send_graph_data_create()
    }

    class ArmplReport {
        +armpl_report_create()
    }
    class FftwReport {
        +fftw_report_create()
    }
    class Ne10Report {
        +ne10_report_create()
    }

    class tcp_client {
        +tcp_client_create()
    }
    class udp_client {
        +udp_client_create()
    }
    class udp_server {
        +udp_server_create()
    }

    Radar *-- "1" SignalIO
    Radar *-- "1" Udp
    Radar *-- "1" SendGraphData
    Radar *-- "1..*" RadarInstance

    RadarInstance *-- PC
    RadarInstance *-- MTI
    RadarInstance *-- MTD
    RadarInstance *-- CFAR
    RadarInstance *-- Cluster
    RadarInstance *-- Report

    ArmplSignalIO ..|> SignalIO
    FftwSignalIO ..|> SignalIO
    Ne10SignalIO ..|> SignalIO

    ArmplPC ..|> PC
    FftwPC ..|> PC
    Ne10PC ..|> PC

    ArmplMTI ..|> MTI
    FftwMTI ..|> MTI
    Ne10MTI ..|> MTI

    ArmplMTD ..|> MTD
    FftwMTD ..|> MTD
    Ne10MTD ..|> MTD

    ArmplCFAR ..|> CFAR
    Armpl1DCFAR ..|> CFAR
    FftwCFAR ..|> CFAR
    Fftw1DCFAR ..|> CFAR
    Ne10CFAR ..|> CFAR
    Ne101DCFAR ..|> CFAR

    ArmplCluster ..|> Cluster
    FftwCluster ..|> Cluster
    Ne10Cluster ..|> Cluster

    ArmplUdp ..|> Udp
    FftwUdp ..|> Udp
    Ne10Udp ..|> Udp

    ArmplTcpSendGraphData ..|> SendGraphData
    ArmplUdpSendGraphData ..|> SendGraphData
    FftwTcpSendGraphData ..|> SendGraphData
    FftwUdpSendGraphData ..|> SendGraphData
    Ne10TcpSendGraphData ..|> SendGraphData
    Ne10UdpSendGraphData ..|> SendGraphData

    ArmplReport ..|> Report
    FftwReport ..|> Report
    Ne10Report ..|> Report

    ArmplSignalIO o-- Socket
    FftwSignalIO o-- Socket
    Ne10SignalIO o-- Socket
    ArmplUdp o-- Socket
    FftwUdp o-- Socket
    Ne10Udp o-- Socket
    ArmplTcpSendGraphData o-- Socket
    ArmplUdpSendGraphData o-- Socket
    FftwTcpSendGraphData o-- Socket
    FftwUdpSendGraphData o-- Socket
    Ne10TcpSendGraphData o-- Socket
    Ne10UdpSendGraphData o-- Socket

    tcp_client ..|> Socket
    udp_client ..|> Socket
    udp_server ..|> Socket
```
