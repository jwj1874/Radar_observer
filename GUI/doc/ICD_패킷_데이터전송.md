# ICD - 패킷 데이터 전송 인터페이스 제어 문서

**문서 번호:** ICD-WPF-NET-001  
**작성일:** 2026-05-08  
**버전:** 1.0  
**시스템명:** WPF Observer - 전술 레이더 관측 시스템  

---

## 목차

1. [개요](#1-개요)
2. [시스템 구성](#2-시스템-구성)
3. [UDP 신호 프레임 프로토콜](#3-udp-신호-프레임-프로토콜)
4. [TCP 그래프 데이터 프로토콜](#4-tcp-그래프-데이터-프로토콜)
5. [제어 명령 프로토콜](#5-제어-명령-프로토콜)
6. [채널 매핑 규격](#6-채널-매핑-규격)
7. [표적 추적 식별 규격](#7-표적-추적-식별-규격)
8. [데이터 저장 규격](#8-데이터-저장-규격)
9. [공통 규칙](#9-공통-규칙)

---

## 1. 개요

### 1.1 목적

본 문서는 WPF Observer 시스템과 레이더 신호 처리 장치 간의 네트워크 데이터 인터페이스를 정의한다. UDP 기반 실시간 신호 프레임 수신, TCP 기반 그래프 데이터 수신, UDP 기반 제어 명령 송신의 세 가지 인터페이스를 포함한다.

### 1.2 적용 범위

| 인터페이스 | 방향 | 프로토콜 | 기본 포트 |
|-----------|------|---------|---------|
| 신호 프레임 수신 | 신호처리기 → WPF Observer | UDP | 7777 |
| 그래프 데이터 수신 | 신호처리기 → WPF Observer | TCP | 9999 |
| 제어 명령 송신 | WPF Observer → 신호발생기 | UDP | 4444 |

### 1.3 용어 정의

| 용어 | 정의 |
|-----|-----|
| Dwell | 레이더가 특정 방위각으로 조사하는 단일 스캔 단위 |
| DwellId | 각 Dwell에 부여되는 고유 순번 (단조 증가) |
| 채널 (Channel) | 앙각(PhiDeg)을 기준으로 분류된 7개의 이산 빔 구역 |
| 표적 (Target) | 단일 Dwell 내에서 CFAR 처리 후 탐지된 개별 반사체 |
| 항적 (Track) | 시간 연속적으로 연결된 동일 표적의 위치 시퀀스 |
| TGT-## | WPF Observer 내부에서 부여하는 항적 식별자 형식 |

---

## 2. 시스템 구성

```
┌─────────────────────────────────────────────────────────────────┐
│                        레이더 신호처리기                           │
│                                                                  │
│  [안테나] → [PC] → [MTI] → [MTD] → [CFAR] → [군집화]           │
│                                          │                       │
│                              UDP:7777 (신호프레임)               │
│                              TCP:9999 (그래프데이터)             │
└────────────────────────────────┬────────────────────────────────┘
                                 │
                    ┌────────────▼────────────┐
                    │      WPF Observer        │
                    │                          │
                    │  UdpSignalMonitorService │
                    │  TcpGraphMonitorService  │
                    │  ControlCommandService   │
                    └────────────┬────────────┘
                                 │ UDP:4444 (제어명령)
                    ┌────────────▼────────────┐
                    │       신호 발생기        │
                    └──────────────────────────┘
```

### 2.1 네트워크 기본 설정

| 항목 | 기본값 | 설명 |
|-----|-------|-----|
| 수신 바인드 IP | `0.0.0.0` | 모든 로컬 인터페이스 수신 |
| 신호 수신 포트 (UDP) | `7777` | Dwell 프레임 수신 |
| 그래프 수신 포트 (TCP) | `9999` | 신호 처리 그래프 수신 |
| 신호처리기 IP | `192.168.1.243` | TCP 발신지 주소 (설정 가능) |
| 신호발생기 IP | `192.168.1.162` | 제어 명령 수신지 |
| 제어 명령 포트 | `4444` | START 명령 송신 |

---

## 3. UDP 신호 프레임 프로토콜

### 3.1 개요

신호처리기는 레이더 Dwell 처리가 완료될 때마다 하나의 UDP 데이터그램을 WPF Observer로 전송한다. 각 데이터그램은 단일 Dwell의 결과를 포함하며, 상태 비저장(Stateless) 방식으로 동작한다.

### 3.2 바이트 순서

**모든 수치 필드는 빅엔디언(Big-Endian, 네트워크 바이트 순서)으로 인코딩한다.**

### 3.3 패킷 구조

#### 3.3.1 헤더 (56바이트 고정)

| 오프셋 (byte) | 크기 (byte) | 타입 | 필드명 | 설명 |
|-------------|-----------|------|-------|-----|
| 0 | 4 | uint32 | DwellId | Dwell 고유 순번 (1부터 시작, 단조 증가) |
| 4 | 4 | uint32 | TargetNum | 이번 Dwell에서 탐지된 표적 수 |
| 8 | 4 | float32 | ThetaDeg | 방위각 (도, Degree) |
| 12 | 4 | float32 | PhiDeg | 앙각 (도, Degree), 범위: -32° ~ +32° |
| 16 | 8 | float64 | PcTime | PC(펄스 압축) 처리 소요시간 (초) |
| 24 | 8 | float64 | MtiTime | MTI(이동표적지시기) 처리 소요시간 (초) |
| 32 | 8 | float64 | MtdTime | MTD(이동표적탐지) 처리 소요시간 (초) |
| 40 | 8 | float64 | CfarTime | CFAR 처리 소요시간 (초) |
| 48 | 8 | float64 | ClusterTime | 군집화 처리 소요시간 (초) |

**헤더 합계: 56바이트**

#### 3.3.2 표적 데이터 블록 (표적당 8바이트, TargetNum회 반복)

| 오프셋 (byte) | 크기 (byte) | 타입 | 필드명 | 설명 |
|-------------|-----------|------|-------|-----|
| 56 + i×8 + 0 | 4 | float32 | DistanceMeters | 표적까지의 경사 거리 (미터) |
| 56 + i×8 + 4 | 4 | float32 | RadialSpeedMetersPerSecond | 표적의 시선 방향 속도 (m/s, 양수=접근) |

> i = 표적 인덱스 (0 ~ TargetNum-1)

#### 3.3.3 전체 패킷 크기

```
총 패킷 크기 = 56 + (TargetNum × 8) [바이트]
```

### 3.4 유효성 검사

WPF Observer는 수신된 UDP 데이터그램에 대해 다음 검사를 수행한다.

| 검사 항목 | 조건 | 실패 시 처리 |
|---------|-----|------------|
| 헤더 크기 | 수신 바이트 ≥ 56 | 프레임 폐기 |
| 전체 크기 일치 | 수신 바이트 == 56 + TargetNum × 8 | 프레임 폐기 |

유효성 검사에 실패한 패킷은 조용히(silently) 폐기되며, 오류 이벤트는 발생하지 않는다.

### 3.5 패킷 예시

TargetNum=2인 경우의 패킷 (총 72바이트):

```
Offset  Hex                     값 (해석)
──────────────────────────────────────────────────────
00-03   00 00 00 0A             DwellId = 10
04-07   00 00 00 02             TargetNum = 2
08-0B   42 48 00 00             ThetaDeg = 50.0°
0C-0F   40 00 00 00             PhiDeg = 2.0°
10-17   3F 50 62 4D D2 F1 A9 FC PcTime ≈ 0.001024 초
18-1F   3F 4C CC CC CC CC CC CD MtiTime ≈ 0.00090 초
20-27   3F 3B 4E 81 04 92 4F CF MtdTime ≈ 0.00042 초
28-2F   3F 3E 60 41 89 37 4B C7 CfarTime ≈ 0.00047 초
30-37   3F 2A 3D 70 A3 D7 0A 3D ClusterTime ≈ 0.00020 초
38-3B   44 63 00 00             Target[0].Distance = 900.0 m
3C-3F   BF 80 00 00             Target[0].RadialSpeed = -1.0 m/s
40-43   44 7A 00 00             Target[1].Distance = 1000.0 m
44-47   3F 00 00 00             Target[1].RadialSpeed = +0.5 m/s
```

### 3.6 수신 처리 흐름

```
UDP 데이터그램 수신
        │
        ▼
유효성 검사 (크기 확인)
        │ 실패 → 폐기
        ▼
헤더 파싱 (DwellId, TargetNum, ThetaDeg, PhiDeg, 5×처리시간)
        │
        ▼
표적 데이터 파싱 (TargetNum개의 Distance, RadialSpeed)
        │
        ▼
채널 할당 (PhiDeg → ChannelId, DwellChannelMapper)
        │
        ▼
항적 식별 (TrackIdentityService.AssignIdentities)
        │
        ▼
수신 타임스탬프 기록 (ReceivedAtUtc = UtcNow)
        │
        ▼
FrameReceived 이벤트 발생 → ViewModel 처리
```

---

## 4. TCP 그래프 데이터 프로토콜

### 4.1 개요

신호처리기는 TCP 연결을 통해 각 Dwell에 대한 신호 처리 행렬(그래프 데이터)을 WPF Observer로 전송한다. 하나의 TCP 세션에서 여러 Dwell의 그래프 데이터를 연속 전송할 수 있다.

### 4.2 바이트 순서

**모든 수치 필드는 빅엔디언(Big-Endian)으로 인코딩한다.**

### 4.3 패킷 구조

#### 4.3.1 그래프 패킷 헤더 (16바이트 고정)

| 오프셋 (byte) | 크기 (byte) | 타입 | 필드명 | 설명 |
|-------------|-----------|------|-------|-----|
| 0 | 4 | uint32 | Magic | 헤더 식별자, 고정값: `0xDEADBEEF` |
| 4 | 4 | uint32 | DwellId | 대응하는 Dwell의 고유 순번 |
| 8 | 4 | uint32 | FastTimeCount | 행 수 (Fast-Time 샘플 수) |
| 12 | 4 | uint32 | PulseCount | 열 수 (펄스 수) |

#### 4.3.2 페이로드 (헤더 직후, 순서대로 5개 행렬)

각 행렬의 크기: `FastTimeCount × PulseCount` 원소  
단, 행렬 1~4는 float32(4바이트/원소), 행렬 5는 int32(4바이트/원소)

| 순번 | 명칭 | 타입 | 설명 |
|-----|-----|------|-----|
| 1 | RawSignalPower | float32[FastTimeCount][PulseCount] | 원시 수신 신호 전력 |
| 2 | PulseCompression | float32[FastTimeCount][PulseCount] | 펄스 압축 출력 |
| 3 | DopplerPowerMap | float32[FastTimeCount][PulseCount] | 도플러 전력 스펙트럼 |
| 4 | CfarThresholdMap | float32[FastTimeCount][PulseCount] | CFAR 임계값 맵 |
| 5 | DetectionMask | int32[FastTimeCount][PulseCount] | 탐지 마스크 (0=미탐지, 0이외=탐지) |

> 저장 순서: 행 우선(Row-major), 빅엔디언

**단일 그래프 패킷 총 크기:**
```
16 + (FastTimeCount × PulseCount) × (4 + 4 + 4 + 4 + 4) [바이트]
= 16 + FastTimeCount × PulseCount × 20 [바이트]
```

#### 4.3.3 종료 신호 (Terminator)

스트림 종료를 알리기 위해 다음 헤더를 전송한다.

| 필드 | 값 |
|-----|---|
| Magic | `0xDEADBEEF` |
| DwellId | `0` |
| FastTimeCount | `0` |
| PulseCount | `0` |

WPF Observer는 `DwellId=0, FastTimeCount=0, PulseCount=0`을 수신하면 해당 연결의 그래프 스트림이 종료된 것으로 판단한다.

### 4.4 연결 관리

- WPF Observer는 TCP 리스너로 동작하며, 신호처리기가 클라이언트로 접속한다.
- 클라이언트당 독립적인 비동기 처리 태스크를 생성한다.
- 연결이 끊어지거나 오류 발생 시 해당 태스크는 종료된다.
- 동시에 복수의 클라이언트 연결을 수락할 수 있다.

### 4.5 유효성 검사

| 검사 항목 | 조건 | 실패 시 처리 |
|---------|-----|------------|
| Magic 값 | 수신값 == 0xDEADBEEF | 연결 종료 |
| 헤더 크기 | 정확히 16바이트 수신 | 연결 종료 |

### 4.6 수신 처리 흐름

```
TCP 클라이언트 접속
        │
        ▼
헤더 수신 (16바이트)
        │
        ├─ Magic ≠ 0xDEADBEEF → 연결 종료
        │
        ├─ DwellId=0, FastTimeCount=0, PulseCount=0 → 스트림 정상 종료
        │
        ▼
페이로드 수신 (5개 행렬 순서대로)
        │
        ▼
파일 저장 (DwellGraphFileStoreService)
  - 행렬 5개 각각 바이너리 파일로 저장
  - DetectionMask는 bool 배열로 변환 저장
        │
        ▼
GraphsSaved 이벤트 발생 (DwellId 전달)
        │
        ▼
다음 헤더 수신 대기 (루프)
```

---

## 5. 제어 명령 프로토콜

### 5.1 개요

WPF Observer는 신호 발생기에 테스트 시작 명령을 UDP로 송신할 수 있다. 단방향 Fire-and-forget 방식으로 동작하며, 수신 확인을 기다리지 않는다.

### 5.2 명령 목록

| 명령 | 페이로드 (UTF-8 문자열) | 용도 |
|-----|----------------------|-----|
| 테스트 시작 | `START` | 신호 발생기 테스트 시작 트리거 |

### 5.3 전송 규격

- **프로토콜:** UDP
- **목적지 IP:** `192.168.1.162` (기본값, 설정 변경 가능)
- **목적지 포트:** `4444` (기본값)
- **인코딩:** UTF-8
- **수신 확인:** 없음

### 5.4 사용 조건

- 운용 모드(Operation Mode) 활성 상태에서만 사용
- 통신 상태가 온라인일 때 유효

---

## 6. 채널 매핑 규격

### 6.1 개요

레이더는 앙각(PhiDeg)에 따라 7개의 이산적 빔 채널로 구분된다. WPF Observer는 수신된 PhiDeg 값을 아래 테이블에 따라 가장 가까운 채널 ID로 매핑한다.

### 6.2 채널 매핑 테이블

| 채널 ID | 기준 앙각 (PhiDeg) | 설명 |
|--------|----------------|-----|
| 1 | -32.0° | 최하단 빔 |
| 2 | -20.5° | 하단 빔 |
| 3 | -10.0° | 하단 중간 빔 |
| 4 | 0.0° | 수평 빔 |
| 5 | +10.0° | 상단 중간 빔 |
| 6 | +20.5° | 상단 빔 |
| 7 | +32.0° | 최상단 빔 |

### 6.3 매핑 알고리즘

수신된 `PhiDeg` 값과 각 기준 앙각의 절대 차이(|PhiDeg - 기준앙각|)가 최소인 채널을 선택한다.

```
GetChannelId(phiDeg):
  min_diff = ∞
  selected = 4 (기본값)
  for each (channelId, referencePhi) in mapping_table:
    diff = |phiDeg - referencePhi|
    if diff < min_diff:
      min_diff = diff
      selected = channelId
  return selected
```

---

## 7. 표적 추적 식별 규격

### 7.1 개요

TrackIdentityService는 수신된 Dwell 프레임의 표적들에게 연속적인 항적 ID(TGT-##)를 부여하고, Dwell 간 표적 연관(Data Association)을 수행한다.

### 7.2 항적 ID 형식

```
형식:  TGT-## (TGT- 접두사 + 2자리 이상 십진수)
예시:  TGT-01, TGT-02, ..., TGT-15
```

### 7.3 연관 알고리즘

#### 7.3.1 입력

- 현재 Dwell의 표적 목록 (채널별 분류)
- 기존 항적 상태 테이블 (내부 유지)

#### 7.3.2 처리 순서

```
1. 채널 ID별로 표적 그룹화
2. 각 채널에 대해:
   a. 현재 채널의 기존 항적 후보 목록 조회
   b. 새 표적과 기존 항적 간 매칭 점수 계산
   c. 최적 매칭 선택 (탐욕 알고리즘)
   d. 매칭된 항적: 상태 업데이트
   e. 미매칭 표적: 신규 항적 생성 (새 TGT-## 부여)
   f. 미매칭 기존 항적: 누락(Missed) 카운트 증가
3. 누락 카운트 초과 항적 만료(Expire) 처리
```

#### 7.3.3 매칭 점수 산출

```
score = |distance_diff_m| + (|angle_diff_deg| × 10.0)
```

낮은 점수일수록 더 좋은 매칭이다.

#### 7.3.4 매칭 임계값

| 파라미터 | 값 | 설명 |
|---------|---|-----|
| 거리 임계값 | 350.0 m | 이 이상 차이 시 매칭 불가 |
| 각도 임계값 | 10.0° | 이 이상 차이 시 매칭 불가 |
| 최대 누락 허용 횟수 | 3회 | 초과 시 항적 만료 |

### 7.4 항적 초기화 조건

DwellId가 직전 처리된 DwellId보다 작은 경우(시퀀스 재시작 감지), 모든 내부 항적 상태를 초기화한다.

### 7.5 좌표 변환

극좌표(distance, phi) → 직교좌표(x, y) 변환:

```
radius_pixels = distance / MaxDetectionRange × PlotRadiusPixels

x = PlotCenterX + sin(phi_rad) × radius_pixels
y = PlotCenterY - cos(phi_rad) × radius_pixels
```

| 파라미터 | 값 |
|---------|---|
| MaxDetectionRange | 5,000 m |
| PlotCenterX, PlotCenterY | 레이더 플롯 캔버스 중심 픽셀 |
| PlotRadiusPixels | 캔버스 반지름 픽셀 |

### 7.6 속도 변환

```
velocity_knots = |radialSpeed_m_s| × 1.94384
```

---

## 8. 데이터 저장 규격

### 8.1 신호 프레임 저장 (메모리)

RadarSignalFrameStoreService는 수신된 신호 프레임을 메모리에 저장한다.

| 항목 | 규격 |
|-----|-----|
| 저장 키 | DwellId (uint32) |
| 저장 방식 | 딕셔너리 (DwellId → 프레임 복사본) |
| 스레드 안전성 | lock(syncRoot) |
| 중복 처리 | 동일 DwellId 수신 시 덮어쓰기 |
| 반환 방식 | 복사본 반환 (원본 보호) |

저장 시 딥카피(Deep Copy)하는 필드:

- DwellId, TargetNum, ThetaDeg, PhiDeg
- PcTime, MtiTime, MtdTime, CfarTime, ClusterTime
- ReceivedAtUtc
- 표적 목록 전체 (각 표적의 모든 필드)

### 8.2 그래프 데이터 저장 (파일)

DwellGraphFileStoreService는 TCP로 수신된 그래프 행렬을 바이너리 파일로 저장한다.

| 저장 항목 | 형식 |
|---------|-----|
| RawSignalPower | float32 바이너리 |
| PulseCompression | float32 바이너리 |
| DopplerPowerMap | float32 바이너리 |
| CfarThresholdMap | float32 바이너리 |
| DetectionMask | bool 배열 바이너리 |
| 행렬 차원 정보 | uint32 쌍 (FastTimeCount, PulseCount) |

분석 모드에서 그래프 파일이 존재하면 "READY", 없으면 "MISSING"으로 표시된다.

---

## 9. 공통 규칙

### 9.1 바이트 순서

모든 네트워크 전송 데이터는 **빅엔디언(Big-Endian)**을 사용한다.  
WPF Observer 내부 파싱 함수:

| 함수 | 처리 타입 | 크기 |
|-----|---------|-----|
| ReadUInt32BigEndian | uint32 | 4바이트 |
| ReadSingleBigEndian | float32 | 4바이트 |
| ReadDoubleBigEndian | float64 | 8바이트 |

### 9.2 통신 상태 감시

WPF Observer는 마지막 데이터 수신 시각을 기준으로 통신 상태를 판단한다.

| 상태 | 조건 |
|-----|-----|
| 온라인 (ONLINE) | 최근 1.0초 이내에 UDP 또는 TCP 데이터 수신 |
| 오프라인 (OFFLINE) | 최근 1.0초 이내에 데이터 수신 없음 |

### 9.3 오류 처리

| 오류 유형 | 처리 방식 |
|---------|---------|
| UDP 파싱 실패 | 해당 프레임 조용히 폐기 |
| TCP 헤더 Magic 오류 | 해당 연결 종료 |
| TCP 연결 단절 | 태스크 종료 (리스너는 유지) |
| SocketException | 무시 후 루프 종료 |
| ObjectDisposedException | 무시 후 루프 종료 |

### 9.4 레이더 시스템 파라미터 (참고)

| 파라미터 | 값 |
|---------|---|
| 안테나 타입 | PESA (위상 배열) |
| 채널 수 | 7채널 |
| 최대 탐지 거리 | 5,000 m |
| 앙각 범위 | -32° ~ +32° |
| 방위각 운용 범위 | -40° ~ +40° |
| 주파수 대역 | X-Band (10 GHz) |
| PRF | 10,000 Hz |
| PRI | 100 μs |
| 펄스폭 | 1.00 μs |
| CFAR 방식 | CA-CFAR |
| 처리 단계 | PC → MTI → MTD → CFAR → 군집화 |

---

*본 문서는 WPF Observer 소스 코드를 기준으로 작성되었습니다.*  
*버전 변경 시 해당 문서를 함께 갱신해야 합니다.*
