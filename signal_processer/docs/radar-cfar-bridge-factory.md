# CFAR - Bridge Pattern + Factory Pattern

`CFARFactory`가 `library`(backend)와 `algo`(algorithm) 두 축을 조합해 구현체를 선택한다.  
클라이언트(`RadarInstance`)는 `CFAR` 인터페이스만 알고, 두 축은 독립적으로 확장 가능하다.

```mermaid
---
config:
  layout: elk
---
classDiagram
    direction TB

    class RadarInstance {
        -cfar CFAR
    }

    class CFARFactory {
        <<factory>>
        +cfar_create(library, algo) CFAR
    }

    class CFAR {
        <<interface>>
        +loop()
        +destroy()
    }

    note for CFAR "Bridge: 클라이언트와 구현체를 분리 및 algo × library 두 축이 독립적으로 확장"

    %% ── algo = cfar (2D sliding window) ──────────────────────────
    class ArmplCFAR {
        +armpl_cfar_create()
    }
    class FftwCFAR {
        +fftw_cfar_create()
    }
    class Ne10CFAR {
        +ne10_cfar_create()
    }

    %% ── algo = 1d_cfar (range-only sliding window) ───────────────
    class Armpl1DCFAR {
        +armpl_1d_cfar_create()
    }
    class Fftw1DCFAR {
        +fftw_1d_cfar_create()
    }
    class Ne101DCFAR {
        +ne10_1d_cfar_create()
    }

    %% ── client ───────────────────────────────────────────────────
    RadarInstance *-- CFAR
    RadarInstance ..> CFARFactory : cfar_create(library, algo)

    %% ── factory returns interface ────────────────────────────────
    CFARFactory ..> CFAR : returns

    %% ── factory creates (algo axis) ──────────────────────────────
    CFARFactory ..> ArmplCFAR   : algo=cfar,    library=armpl
    CFARFactory ..> FftwCFAR    : algo=cfar,    library=fftw
    CFARFactory ..> Ne10CFAR    : algo=cfar,    library=ne10
    CFARFactory ..> Armpl1DCFAR : algo=1d_cfar, library=armpl
    CFARFactory ..> Fftw1DCFAR  : algo=1d_cfar, library=fftw
    CFARFactory ..> Ne101DCFAR  : algo=1d_cfar, library=ne10

    %% ── bridge implementations ───────────────────────────────────
    ArmplCFAR   ..|> CFAR
    FftwCFAR    ..|> CFAR
    Ne10CFAR    ..|> CFAR
    Armpl1DCFAR ..|> CFAR
    Fftw1DCFAR  ..|> CFAR
    Ne101DCFAR  ..|> CFAR
```

## 두 패턴의 역할

| 패턴 | 적용 위치 | 목적 |
|---|---|---|
| **Bridge** | `CFAR` 인터페이스 | 클라이언트(`RadarInstance`)를 구현체에서 분리. `algo` × `library` 두 축이 서로 영향 없이 확장됨 |
| **Factory** | `CFARFactory.cfar_create(library, algo)` | 두 파라미터 조합으로 올바른 구현체를 선택해 반환. 클라이언트는 구체 클래스 이름을 모름 |

## 확장 예시

- **새 backend 추가** (예: `cuda`): `CudaCFAR`, `Cuda1DCFAR` 구현 + factory에 분기 추가. 기존 코드 무변경.
- **새 algorithm 추가** (예: `2d_os_cfar`): 각 backend별 구현 + factory에 분기 추가. 기존 코드 무변경.
