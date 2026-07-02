# 레이더 연구소 4팀 과제 ARM 신호처리 관측 도구

## 소개

이 프로젝트는 **레이더 연구소 4팀 과제 ARM 환경에서 구현된 신호처리 결과를 시각화하고 검증하기 위한 WPF 기반 관측 도구**입니다.  
운용 중 들어오는 레이더 신호와 처리기 결과를 수신하여 표적, 드웰, 처리 시간, 그래프 데이터를 한 화면에서 확인할 수 있도록 구성되어 있습니다.

이 도구는 크게 두 가지 목적을 갖습니다.

- **신호처리 검증**
  - 드웰 단위 처리 결과 확인
  - 처리 시간 추이 확인
  - RAW / PC / DOPPLER / CFAR / MASK 상태 확인
  - 분석 항적 지도 기반 선택형 검토
- **운용 관측**
  - 실시간 레이더 플롯 표시
  - 표적 목록 및 표적 상세 확인
  - 스냅샷 및 처리 시간 모니터링
  - 칼만 필터 기반 표적 이동 보정 확인

## 주요 기능

- **운용 모드**
  - 실시간 탐지 화면 표시
  - 표적 목록, 표적 상세, 레이더 스냅샷 제공
  - 처리 시간 그래프 제공
  - 칼만 필터 ON/OFF 토글 지원
- **분석 모드**
  - 저장된 드웰 목록 조회
  - 드웰 범위 필터 적용
  - 분석 항적 지도에서 점 선택 기반 확인
  - 선택 드웰 처리 시간 및 그래프 상태 확인
- **설정**
  - 언어 전환 지원
  - 레이더/처리기/신호기 IP, Port 설정
  - 설정 저장 후 재실행 시 유지

## 대상 환경

- Windows
- .NET Framework 4.7.2
- WPF
- `HelixToolkit.Wpf 2.27.3`

## 프로젝트 구성

- `Views/`
  - 화면 UI 구성
- `ViewModels/`
  - 화면 상태 및 바인딩 로직
- `Services/`
  - UDP/TCP 수신, 제어 명령, 파일 저장, 칼만 필터 처리
- `Models/`
  - 레이더 프레임, 표적, 항적, 타임라인 데이터 모델
- `Properties/Settings.settings`
  - 사용자 설정 정의

## 통신 및 데이터 흐름

이 애플리케이션은 아래 흐름으로 동작합니다.

1. `UdpSignalMonitorService`
   - 레이더 신호 프레임 수신
2. `TcpGraphMonitorService`
   - 처리기 그래프/분석 데이터 수신
3. `RadarSignalFrameStoreService`
   - 프레임 저장 및 분석용 데이터 보관
4. `DwellGraphFileStoreService`
   - 드웰 그래프 데이터 관리
5. `KalmanTrackFilterService`
   - 실시간 표적 이동 보정 및 예측
6. `ControlCommandService`
   - 시험 시작 신호 전송

## 사용 방법

### 1. 실행

Visual Studio에서 `wpf_observer.sln`을 열고 실행합니다.

또는 명령행에서 빌드할 수 있습니다.

```powershell
dotnet build wpf_observer.csproj
```

주의:
- 현재 환경에 따라 `NuGet` SSL 인증서 문제로 복원이 실패할 수 있습니다.
- Visual Studio 개발 환경에서 실행하는 것이 가장 안정적입니다.

### 2. 상단 모드 선택

상단에서 원하는 모드를 선택합니다.

- `운용 모드`
  - 실시간 표적 관측용
- `분석 모드`
  - 저장된 드웰과 처리 결과 검토용

### 3. 설정

상단 설정 아이콘에서 다음 값을 변경할 수 있습니다.

- 언어
- Radar Processor Signal IP / Port
- Radar Receiver IP / Port
- Processor Listen Port
- Signal Generator Port

설정 저장 시:

- 값이 사용자 설정에 저장됩니다.
- 통신 서비스가 새 설정 기준으로 다시 적용됩니다.

### 4. 운용 모드 사용

운용 모드에서는 다음 영역을 확인할 수 있습니다.

- 레이더 스냅샷
- 처리 시간 그래프
- 실시간 레이더 플롯
- 표적 목록
- 표적 상세

추가 기능:

- 표적 클릭 시 상세 정보 확인
- 칼만 필터 버튼으로 추적 보정 ON/OFF
- 시험 시작 버튼으로 신호기 제어 명령 전송

### 5. 분석 모드 사용

분석 모드에서는 다음 순서로 확인합니다.

1. 드웰 목록에서 관심 구간 선택
2. 필요 시 시작/끝 드웰 범위 필터 적용
3. 항적 지도에서 관심 점 선택
4. 선택 드웰의 처리 시간과 그래프 상태 확인

확인 가능한 항목:

- 선택 드웰 처리 시간
- 분석 항적 지도
- RAW / PC / DOPPLER / CFAR / MASK 상태
- 각 처리 단계 결과 요약

## 설정 저장 위치

설정은 `Properties/Settings.settings`에 정의되어 있으며, 실행 중에는 `Properties.Settings.Default`를 통해 읽고 저장합니다.  
실제 사용자 값은 Windows 사용자 설정 저장소(`user.config`)에 저장됩니다.

현재 저장되는 대표 항목:

- 선택 언어
- 레이더 수신 IP / Port
- 처리기 수신 Port
- 신호기 제어 Port

## 화면 언어 표시 방식

각 뷰가 설정 파일을 직접 읽는 구조는 아닙니다.

동작 방식:

1. 앱 시작 시 ViewModel이 설정을 읽음
2. 선택 언어를 기준으로 제목/라벨 문자열 생성
3. 각 XAML View는 해당 문자열 속성에 바인딩
4. 언어 변경 시 `PropertyChanged`로 화면 갱신

즉, 화면은 설정 저장소를 직접 참조하지 않고 **ViewModel이 제공하는 표시용 텍스트 속성**을 사용합니다.

## 개발 참고

- 메인 진입 화면: `MainWindow.xaml`
- 메인 상태 관리: `ViewModels/MainDashboardViewModel*.cs`
- 운용 화면: `Views/OperationDashboardView.xaml`
- 분석 화면: `Views/AnalysisDashboardView.xaml`
- 설정 화면: `Views/SettingsView.xaml`

## 과제 목적 관점의 기대 효과

이 도구는 ARM 환경에서 구현된 신호처리 결과를 단순 표시하는 수준을 넘어,

- 실시간 운용 관측
- 처리 결과 검증
- 드웰 단위 비교 분석
- 추적 보정 효과 확인

을 하나의 UI 안에서 수행할 수 있도록 돕는 것을 목표로 합니다.

