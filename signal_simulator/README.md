# UDP Sender App

`DTT_PROC_DATA.dat` 파일을 dwell 단위로 읽고, 운용통제 PC의 UDP 시작 신호를 받은 뒤 IQ 데이터를 UDP 패킷으로 송신하는 프로그램입니다.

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
│   ├── StartSignalReceiver.hpp
│   └── UdpSender.hpp
└── Src/
    ├── FileReader.cpp
    ├── PacketHandler.cpp
    ├── PacketStreamer.cpp
    ├── StartSignalReceiver.cpp
    ├── UdpSender.cpp
    └── main.cpp
```

## Data File

송신할 데이터 파일은 프로젝트 루트에 둡니다.

```text
DTT_PROC_DATA.dat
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
데이터 파일, Dwell 주기, 제어명령 수신 포트, 신호처리기 ip주소 및 수신 포트 변경은 run.sh의 인자들 수정을 통해 변경 가능

실행 후 프로그램은 바로 송신하지 않고 UDP 시작 신호를 기다립니다.

```text
[INFO] waiting for UDP start signal on port 4444 (command: START)
```

## Start Signal

운용통제 PC에서 송신 PC로 `START` 문자열을 UDP로 보내면 데이터 송신이 시작됩니다.

```bash
echo -n START | nc -u <송신PC_IP> 4444
```

현재 시작 신호 수신 포트는 `4444`입니다.

## UDP Data Output

시작 신호를 받은 뒤 프로그램은 `UdpSender`를 통해 다음 주소로 데이터를 송신합니다.

```text
127.0.0.1:9000
```

대상 IP와 포트는 `Src/main.cpp`의 `UdpSender sender(...)`에서 수정할 수 있습니다.

## Notes

- `*.dat` 파일과 `build/` 디렉터리는 Git에서 무시됩니다.
- UDP 시작 신호는 현재 송신자 IP 제한 없이 `START` 문자열만 확인합니다.
- 패킷 payload 최대 크기는 `Inc/PacketHeader.hpp`의 `MAX_PAYLOAD_SIZE`에서 관리합니다.
