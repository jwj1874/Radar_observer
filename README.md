# Observer — 전술 레이더 신호처리 및 관측 시스템

레이더 IQ 원시신호를 실시간으로 수신 → 신호처리(PC/MTI/MTD/CFAR/Clustering) → 표적 탐지 → GUI 관측/분석까지 이어지는 파이프라인 전체를 직접 구현한 프로젝트입니다. 신호발생기(시뮬레이터), 신호처리기(DSP 엔진), 운용/분석 GUI 3개 프로세스가 UDP/TCP로 통신하며 하나의 시스템으로 동작합니다.

## 시스템 구성도

```
[signal_simulator]  --UDP(IQ, 9000)-->  [signal_processer]  --UDP(표적, 7777)-->  [GUI: wpf_observer]
   (.dat 파일 재생)                        (PC→MTI→MTD→CFAR→Cluster)   --TCP(그래프, 9999)-->        (운용/분석 화면)
        <-------------------------------- UDP(제어명령 START, 4444) ------------------------------------
```

- **signal_simulator → signal_processer**: 저장된 IQ 데이터를 dwell 단위로 UDP 송신 (레이더 원시신호 흉내)
- **signal_processer**: 수신 IQ를 실시간 파이프라인(Pulse Compression → MTI → MTD → CFAR → Clustering)으로 처리
- **signal_processer → GUI**: 탐지된 표적 목록은 UDP, 시각화용 dwell 맵(파워/임계값/탐지마스크 등)은 TCP로 전송
- **GUI → signal_simulator**: 운용자가 GUI에서 시작 명령을 UDP로 보내면 시뮬레이터가 송신을 개시

## 폴더별 요약

| 폴더 | 역할 |
|---|---|
| [`signal_simulator/`](signal_simulator) | C++. 녹화된 IQ 데이터(`.dat`)를 읽어 UDP 시작 신호를 받으면 dwell 단위로 재생 송신하는 신호발생기(시뮬레이터). |
| [`signal_processer/`](signal_processer) | C. ARM 타겟(ArmPL/FFTW/NE10 백엔드 교체 가능)에서 도는 실제 레이더 DSP 엔진. IQ 수신 → 신호처리 → 표적/그래프 데이터 송신까지의 핵심 로직. |
| [`GUI/`](GUI) | C# WPF 데스크톱 앱(`wpf_observer`). 운용 모드(실시간 탐지맵, 표적 리스트, 시스템 상태)와 분석 모드(dwell별 그래프, 트랙맵, 처리시간 통계) 제공. `doc/`에 통신 프로토콜(ICD) 문서 포함. |
| [`Observer_MKL_Porting/`](Observer_MKL_Porting) | `signal_processer`를 ARM 보드 없이도 개발/검증할 수 있도록 x86 + Intel MKL로 재작성한 C++ 버전(`signal_processer_cpp`)과, 이를 위한 시뮬레이터 자동실행 버전(`signal_simulator_autostart`). GUI 없이 결과를 파일로 저장하고 Python/HTML 뷰어로 시각화. |
| `옵저버 프로젝트 결과보고서*.pdf`, `프로젝트소개영상.mp4` | 프로젝트 결과 보고서 및 소개 영상. |

## 각 하위 프로젝트 문서

더 자세한 빌드/실행 방법은 각 폴더의 README를 참고하세요.

- [signal_simulator/README.md](signal_simulator/README.md)
- [signal_processer/README.md](signal_processer/README.md)
- [Observer_MKL_Porting/signal_processer_cpp/README.md](Observer_MKL_Porting/signal_processer_cpp/README.md)
- [Observer_MKL_Porting/signal_simulator_autostart/README.md](Observer_MKL_Porting/signal_simulator_autostart/README.md)
- [GUI/doc/ICD_패킷_데이터전송.md](<GUI/doc/ICD_패킷_데이터전송.md>) — 네트워크 프로토콜 규격
- [GUI/doc/ICD_사용자운용방법.md](<GUI/doc/ICD_사용자운용방법.md>) — GUI 운용 방법
