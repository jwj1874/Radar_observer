# Codex Overview

This file is for fast re-entry into the codebase. Read this first before opening random files.

## One-Sentence Purpose

WPF MVVM observer app for a radar signal-processing pipeline:
- `UDP` carries live dwell/frame/target/processing-time data for operation mode.
- `TCP` carries per-dwell graph matrices for analysis mode.
- Both streams are joined by `dwellId`.

## First Files To Read

1. `Views/Common/MainDashboardView.xaml.cs`
2. `ViewModels/MainDashboardViewModel.cs`
3. `ViewModels/MainDashboardViewModel.Settings.cs`
4. `ViewModels/MainDashboardViewModel.SignalMonitoring.cs`
5. `ViewModels/MainDashboardViewModel.Tracking.cs`
6. `ViewModels/MainDashboardViewModel.Analysis.cs`
7. `Services/UdpSignalMonitorService.cs`
8. `Services/TcpGraphMonitorService.cs`
9. `Services/RadarSignalFrameStoreService.cs`
10. `Services/DwellGraphFileStoreService.cs`

If you only have 3 minutes, read files `2, 4, 5, 6, 7, 8`.

## Runtime Shape

- `MainDashboardView` creates one `MainDashboardViewModel`.
- That ViewModel is the application hub.
- It owns:
  - communication services
  - in-memory frame storage
  - graph file storage
  - Kalman filter state
  - mode state
  - localization strings
  - operation/analysis UI state

This is not a many-ViewModel app. It is mostly a single large dashboard ViewModel split into partial class files by responsibility.

## Main Mental Model

Think in 3 layers:

1. `Ingress`
   - UDP live frame receiver
   - TCP graph receiver
2. `State Hub`
   - `MainDashboardViewModel`
   - `RadarSignalFrameStoreService`
   - `DwellGraphFileStoreService`
3. `Presentation`
   - Operation mode views consume latest live state
   - Analysis mode views consume stored frames + stored graph files

## Mode Split

### Operation Mode

Goal: show the latest tactical/live radar situation.

Uses:
- latest UDP frame
- current tracks
- processing interval timeline
- Kalman-corrected positions if enabled

Main files:
- `Views/Operation/OperationDashboardView.xaml`
- `ViewModels/MainDashboardViewModel.Tracking.cs`
- `ViewModels/MainDashboardViewModel.SignalDisplay.cs`

### Analysis Mode

Goal: inspect recorded dwell data and verify signal-processing outputs.

Uses:
- stored dwell frames from memory
- stored graph binaries on disk
- dwell filter + channel filter
- selected dwell + selected analysis track point

Main files:
- `Views/Analysis/AnalysisDashboardView.xaml`
- `ViewModels/MainDashboardViewModel.Analysis.cs`
- `Views/Analysis/AnalysisDwellGraphView.xaml.cs`

## Data Flow

### 1. UDP live frame flow

`UdpSignalMonitorService`
-> parses packet into `RadarSignalFrame`
-> raises `FrameReceived`
-> `MainDashboardViewModel.SignalMonitoring`
-> save snapshot into `RadarSignalFrameStoreService`
-> mark communication online
-> `ApplySignalFrame`
-> update latest display + tracks + timeline + sound

Important result:
- operation mode updates immediately from UDP
- analysis mode can later reuse the saved frame snapshots

### 2. TCP graph flow

`TcpGraphMonitorService`
-> accepts graph payload for one `dwellId`
-> reads dimensions + 4 float matrices + 1 detection mask
-> saves them through `DwellGraphFileStoreService`
-> raises `GraphsSaved`
-> VM marks communication online

Important result:
- graphs are not kept in memory as the primary source
- graphs are persisted to `Resources/data/*.bin`
- analysis graph views reopen files from disk when selected

## Key Join Rule

`dwellId` is the join key between:
- UDP frame metadata
- TCP graph data
- analysis dwell selection

If dwell matching breaks, the analysis experience breaks even if both receivers individually work.

## Packet Formats

### UDP packet

Big-endian:

- `uint32 dwellId`
- `uint32 targetNum`
- `float thetaDeg`
- `float phiDeg`
- `double pcTime`
- `double mtiTime`
- `double mtdTime`
- `double cfarTime`
- `double clusterTime`
- repeated target block:
  - `float distanceMeters`
  - `float radialSpeedMetersPerSecond`

Notes:
- header size = `56`
- target block size = `8`
- exact size check is enforced

### TCP graph packet

Big-endian header:

- `uint32 magic` = `0xDEADBEEF`
- `uint32 dwellId`
- `uint32 fastTimeCount`
- `uint32 pulseCount`

Then payload order:

1. raw signal map: `float[fastTimeCount, pulseCount]`
2. pulse compression map: `float[fastTimeCount, pulseCount]`
3. doppler power map: `float[fastTimeCount, pulseCount]`
4. threshold map: `float[fastTimeCount, pulseCount]`
5. detection mask: `int32[fastTimeCount, pulseCount]`

## Storage Model

### In memory

`RadarSignalFrameStoreService`
- key: `dwellId`
- value: cloned `RadarSignalFrame`
- purpose: analysis dwell list and reuse of previously received live frames

### On disk

`DwellGraphFileStoreService`
- base path default: `AppDomain.CurrentDomain.BaseDirectory/Resources/data`
- one metadata file per dwell
- one binary file per graph kind

Current suffix mapping:
- `RawSignalPower` -> `rxsig_power_map`
- `PulseCompression` -> `pc_map`
- `DopplerPowerMap` -> `power_map`
- `CfarThresholdMap` -> `threshold_map`
- `DetectionMask` -> `det_mask`

## Tracking Model

Track lifecycle is simple:

- packet target enters
- channel assigned from dwell sequence
- track identity assigned by short-range position association
- cartesian plot coordinates calculated from distance + `phi`
- optional Kalman smoothing/prediction applied
- tracks survive brief misses and expire after several unmatched dwells

Important caveat:
- `TrackIdentityService` issues display IDs like `TGT-01`, `TGT-02`, ...
- matching is based on recent position similarity, not upstream truth IDs
- a target can keep its ID through a few missed dwells if it reappears nearby

## Localization Model

Localization is ViewModel-string-driven, not resource-binding-driven.

- setting source: `Properties.Settings`
- runtime switch: `SelectedLanguage`
- helper: `IsEnglish`
- UI text refresh: `RaiseLocalizationChanged()`

If text does not update after language changes, check whether its property name is included in `RaiseLocalizationChanged()`.

## Settings / Reconfiguration Rule

Communication settings are applied at runtime by rebuilding services:

`SaveSettings`
-> validate ports / Kalman values
-> `ReconfigureCommunicationServices()`
-> dispose old UDP/TCP services
-> create new UDP/TCP/control services
-> restart listeners

If a network change looks ignored, start in `MainDashboardViewModel.Settings.cs`.

## Graph Rendering Model

Analysis graphs are rendered in `AnalysisDwellGraphView`.

Pipeline:
- read graph dimensions
- read `.bin` matrix
- convert to dB
- normalize to a fixed 3D display box
- build `MeshGeometry3D`
- color with generated bitmap texture
- overlay detection points for doppler when mask exists

This is presentation-heavy code, not algorithm-heavy code.
If graphs look wrong, first check:
- file path
- dimensions metadata
- file byte count
- row/column interpretation
- endian assumptions at network ingress

## Files By Responsibility

### Core hub

- `ViewModels/MainDashboardViewModel.cs`
  - construction, service ownership, commands, timers

### Mode state

- `ViewModels/MainDashboardViewModel.Mode.cs`
  - current mode, communication status, Kalman toggle

### Settings + localization

- `ViewModels/MainDashboardViewModel.Settings.cs`
  - persisted settings, runtime reconfigure, UI strings

### Live ingress handling

- `ViewModels/MainDashboardViewModel.SignalMonitoring.cs`
  - event handlers from UDP/TCP services

### Live display + timing text

- `ViewModels/MainDashboardViewModel.SignalDisplay.cs`
  - latest dwell labels, processing interval graph data

### Track updates

- `ViewModels/MainDashboardViewModel.Tracking.cs`
  - apply frame, create/update/remove tracks, Kalman prediction

### Analysis state

- `ViewModels/MainDashboardViewModel.Analysis.cs`
  - dwell filtering, selected dwell, selected analysis point, graph status

## Common Debug Entry Points

### "Operation mode shows nothing"

Check:
- `UdpSignalMonitorService.Start()`
- configured bind IP/port
- packet size matches parser expectation
- `SignalService_FrameGenerated`
- `ApplySignalFrame`

### "Analysis dwell list exists but graphs missing"

Check:
- `TcpGraphMonitorService`
- graph file save path
- `dwellId` alignment with UDP frames
- `.meta.bin` existence
- `GraphFileExists`

### "Language changed but some labels stayed old"

Check:
- whether the property exists in `RaiseLocalizationChanged()`

### "Tracks jump or disappear strangely"

Check:
- `GetSweepSectorIndex`
- stale-track removal logic
- Kalman on/off state
- upstream channel assignment assumptions

## Important Caveats

- The app mixes real-time monitoring and post-hoc analysis in one ViewModel. Keep that in mind before refactoring.
- Analysis graphs are disk-backed, not memory-backed.
- The frame store clones objects on save/get; mutations to returned frames do not update stored state.
- README is not the fastest architecture source. Trust code and this file first.

## Safe Change Strategy

When changing behavior, classify the change first:

1. UDP ingestion issue
2. TCP graph ingestion issue
3. operation-only presentation issue
4. analysis-only presentation issue
5. shared ViewModel state issue
6. localization/settings issue

This classification usually tells you which partial file to open first.

## Fast Re-Entry Checklist

When coming back later:

1. Open `MainDashboardViewModel.cs`
2. Open `MainDashboardViewModel.SignalMonitoring.cs`
3. Open `MainDashboardViewModel.Tracking.cs`
4. Open `MainDashboardViewModel.Analysis.cs`
5. Open `UdpSignalMonitorService.cs`
6. Open `TcpGraphMonitorService.cs`
7. Only then inspect the specific View/XAML you need

That path restores context fastest.
