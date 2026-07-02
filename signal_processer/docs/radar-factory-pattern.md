# Radar Factory Pattern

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

    class SignalIOFactory {
        <<factory>>
        +signal_io_create()
    }
    class PCFactory {
        <<factory>>
        +pc_create()
    }
    class MTIFactory {
        <<factory>>
        +mti_create()
    }
    class MTDFactory {
        <<factory>>
        +mtd_create()
    }
    class CFARFactory {
        <<factory>>
        +cfar_create(algo)
    }
    class ClusterFactory {
        <<factory>>
        +cluster_create()
    }
    class UdpFactory {
        <<factory>>
        +udp_create()
    }
    class SendGraphDataFactory {
        <<factory>>
        +send_graph_data_create(proto)
    }
    class ReportFactory {
        <<factory>>
        +report_create()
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

    Radar ..> SignalIOFactory : calls
    Radar ..> UdpFactory : calls
    Radar ..> SendGraphDataFactory : calls
    Radar ..> PCFactory : calls
    Radar ..> MTIFactory : calls
    Radar ..> MTDFactory : calls
    Radar ..> CFARFactory : calls
    Radar ..> ClusterFactory : calls
    Radar ..> ReportFactory : calls

    SignalIOFactory ..> SignalIO : returns
    PCFactory ..> PC : returns
    MTIFactory ..> MTI : returns
    MTDFactory ..> MTD : returns
    CFARFactory ..> CFAR : returns
    ClusterFactory ..> Cluster : returns
    UdpFactory ..> Udp : returns
    SendGraphDataFactory ..> SendGraphData : returns
    ReportFactory ..> Report : returns

    SignalIOFactory ..> ArmplSignalIO : creates
    SignalIOFactory ..> FftwSignalIO : creates
    SignalIOFactory ..> Ne10SignalIO : creates

    PCFactory ..> ArmplPC : creates
    PCFactory ..> FftwPC : creates
    PCFactory ..> Ne10PC : creates

    MTIFactory ..> ArmplMTI : creates
    MTIFactory ..> FftwMTI : creates
    MTIFactory ..> Ne10MTI : creates

    MTDFactory ..> ArmplMTD : creates
    MTDFactory ..> FftwMTD : creates
    MTDFactory ..> Ne10MTD : creates

    CFARFactory ..> ArmplCFAR : creates
    CFARFactory ..> Armpl1DCFAR : creates
    CFARFactory ..> FftwCFAR : creates
    CFARFactory ..> Fftw1DCFAR : creates
    CFARFactory ..> Ne10CFAR : creates
    CFARFactory ..> Ne101DCFAR : creates

    ClusterFactory ..> ArmplCluster : creates
    ClusterFactory ..> FftwCluster : creates
    ClusterFactory ..> Ne10Cluster : creates

    UdpFactory ..> ArmplUdp : creates
    UdpFactory ..> FftwUdp : creates
    UdpFactory ..> Ne10Udp : creates

    SendGraphDataFactory ..> ArmplTcpSendGraphData : creates
    SendGraphDataFactory ..> ArmplUdpSendGraphData : creates
    SendGraphDataFactory ..> FftwTcpSendGraphData : creates
    SendGraphDataFactory ..> FftwUdpSendGraphData : creates
    SendGraphDataFactory ..> Ne10TcpSendGraphData : creates
    SendGraphDataFactory ..> Ne10UdpSendGraphData : creates

    ReportFactory ..> ArmplReport : creates
    ReportFactory ..> FftwReport : creates
    ReportFactory ..> Ne10Report : creates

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
```
