# UDP Sender App (autostart)

`../signal_simulator`를 복사해서 만든 변형입니다. 원본은 UDP 시작 신호(`START<N>`)를 받아야 송신을 시작하지만, 이 버전은 **프로그램을 실행하는 즉시** `DTT_PROC_DATA_<N>.dat` 파일을 dwell 단위로 읽어 IQ 데이터를 UDP로 송신합니다. 시작 신호를 기다리는 부분(`StartSignalReceiver`)만 제거했고 나머지 송신 로직(`FileReader`/`PacketHandler`/`PacketStreamer`/`UdpSender`)은 원본과 동일합니다.

## Directory Structure

```text
.
├── CMakeLists.txt
├── build.sh
├── run.sh
├── Inc/
│   ├── FileReader.hpp
│   ├── PacketHandler.hpp
│   ├── PacketHeader.hpp
│   ├── PacketStreamer.hpp
│   └── UdpSender.hpp
└── Src/
    ├── FileReader.cpp
    ├── PacketHandler.cpp
    ├── PacketStreamer.cpp
    ├── UdpSender.cpp
    └── main.cpp
```

## Data File

송신할 데이터 파일은 프로젝트 루트에 둡니다.

```text
DTT_PROC_DATA_<NN>.dat   (예: DTT_PROC_DATA_00.dat)
```

파일 경로는 CMake 빌드 시 `DATA_DIR`로 프로젝트 루트가 주입되므로, 실행 위치가 달라도 같은 파일을 읽습니다.

## Build

```bash
./build.sh
```

위 스크립트는 내부적으로 다음 명령을 실행합니다.

```bash
cmake -S . -B build
cmake --build build
```

## Run

```bash
./run.sh
```

원본과 달리 시작 신호를 기다리지 않고 **실행하자마자 바로 송신을 시작**합니다.

```text
Base name: SIGNAL_DATA/DTT_PROC_DATA  Dwell: 51200 us  Index: 0  Dest: 192.168.10.2:9000
[INFO] transmission done (index=0)
```

전송이 끝나면 프로그램은 종료됩니다 (원본처럼 다음 시작 신호를 기다리며 계속 떠 있지 않음).

## 인자

```bash
./build/udp_sender_app <base_name> <dwell_duration_us> <file_index> <dest_ip> <dest_port>
```

- `base_name`: 데이터 파일 베이스명 (예: `SIGNAL_DATA/DTT_PROC_DATA` → `SIGNAL_DATA/DTT_PROC_DATA_<file_index>.dat`)
- `dwell_duration_us`: dwell 주기 (마이크로초)
- `file_index`: 읽을 파일의 인덱스 (원본에서 `START<N>` 신호로 넘기던 `N`을 대신함)
- `dest_ip`, `dest_port`: 신호처리기가 IQ 데이터를 받을 주소

`run.sh`에서 이 값들을 수정할 수 있습니다.

## Notes

- `*.dat` 파일과 `build/` 디렉터리는 Git에서 무시됩니다.
- 패킷 payload 최대 크기는 `Inc/PacketHeader.hpp`의 `MAX_PAYLOAD_SIZE`에서 관리합니다.
- 시작 신호를 기다리는 원본 동작이 필요하면 `../signal_simulator`를 그대로 쓰면 됩니다.
