# RealRTS MVP

`ARCHIT.md` 설계를 따라 만든 첫 MVP다. 지도는 실제 해안선(Natural Earth 1:50m, 유럽 중심 6,200 km × 6,200 km)을 쓰고, 편제는 6단계(집단군~중대)다. C++20 코어에 시뮬레이션 LOD(집계·복원)를 구현했고, Godot 4.7 화면에서 플레이할 수 있다.

## 구조

| 경로 | 내용 |
| --- | --- |
| `core/` | Godot에 의존하지 않는 C++20 시뮬레이션 코어 (정적 라이브러리) |
| `gdext/` | GDExtension 브리지 (`RtsMap`, `RtsSim`) |
| `game/` | Godot 4.7 프로젝트 (GDScript: 카메라, 지도 스트리밍, 심볼, UI) |
| `tests/` | 코어 단위 테스트 `realrts_tests`, 틱 벤치마크 `realrts_bench` |
| `tools/map/project_land.py` | 지도 빌드 1단계: 원본 다운로드, 방위정거도법 투영, 매니페스트 작성 |
| `tools/mapbuild/` | 지도 빌드 2단계: 폴리곤을 래스터화해 `.rmap` 패키지 생성 |
| `external/godot-cpp` | godot-cpp 10.0.0 (API 4.7) |

### 코어 클래스 (데이터는 struct, 로직은 역할별 class)

- `ActiveTable`: 활성 제대의 SoA 열, 슬롯+세대 핸들, swap-remove 역매핑
- `OrbatBuilder` / `OrbatIndexer` / `OrbatQuery`: 깊이 우선 ID로 하위 트리·자식·중대를 연속 범위로 조회
- `CommandSystem`, `MovementSystem`, `SupplySystem`: 명령 적용, 이동, 보급 규칙
- `LodSystem` + `AggregationService`: 집계와 분해를 평가한 뒤 틱 경계에서 커밋, 복원 시 수량 배분
- `SpatialGrid`: 동적 부대 공간 인덱스 (CSR 격자)
- `SnapshotBuilder`: 확정 상태로부터 제대별 표시 값을 만든다 (같은 수량을 두 번 합산하지 않음)
- `SaveGameSerializer`, `StateHasher`, `InvariantChecker`
- `TerrainGrid`, `ChunkMesher` (마칭 스퀘어 삼각분할), `PolygonRasterizer`
- `Simulation`: 틱 순서(명령 → 갱신 → 공간 인덱스 → LOD 커밋 → 스냅샷)를 조율하는 파사드

## 빌드

Visual Studio 2022 이상(MSVC)이 필요하다. CMake와 Ninja는 VS에 포함된 것을 사용한다.

```bat
build.bat Release            :: 코어, 테스트, 지도 도구, GDExtension(game/bin/*.dll)
build.bat Release nogdext    :: Godot 바인딩 없이 코어만
build\tests\realrts_tests.exe
build\tests\realrts_bench.exe 6 200
```

지도를 다시 만들 때:

```bat
python tools\map\project_land.py --lat0 50 --lon0 15 --extent-km 6200
build\tools\mapbuild\realrts_mapbuild.exe data\build\rings.bin game\data\europe.rmap 2048 4
copy data\build\manifest.json game\data\europe.manifest.json
```

## 실행

Godot 4.7로 `game/project.godot`를 열고 실행한다(F5). 헤드리스 스모크 테스트는 다음과 같이 실행한다.

```bat
Godot_v4.7.2-stable_win64_console.exe --headless --path game --script res://tests/smoke_test.gd
```

| 입력 | 동작 |
| --- | --- |
| 좌클릭 | 현재 표시 제대에서 부대 선택 (편제 트리에서도 선택, 더블클릭하면 그 위치로 이동) |
| 우클릭 | 선택 부대 이동 명령 (바다는 거부, 일시정지 중이면 재개 후 적용) |
| 휠 / 가운데 드래그 / WASD | 확대·축소 / 이동 |
| Space, 1–4 | 일시정지, 배속 (x1, x2, x4, x8) |
| H | 정지 명령 |
| L | 자동 집계 켜기/끄기 |
| F3 | 청크 경계 표시 |
| F5 / F9 | 빠른 저장 / 불러오기 (`user://quicksave.rsav`) |
| Home | 전체 지도 보기 |

## MVP에서 정한 값 (ARCHIT.md 9장 항목의 임시 결정)

- 전장: 50°N 15°E 중심 구면 방위정거도법, 6,200 km 정사각형. 기준 격자는 2048² (셀 약 3 km), LOD 5단계, 청크당 128×128칸
- 원본: Natural Earth 1:50m Land v5.1.2 (퍼블릭 도메인). 출처는 `game/data/europe.manifest.json`에 기록
- 고정 틱: 1배속 기준 10 Hz, 1틱 = 게임 시간 60초, 프레임당 최대 8틱
- 편제: 진영마다 분기 수 3 (집단군 1 → 중대 243, 진영당 364개 부대)
- 집계 진입 조건: 직계 자식이 모두 활성 상태이고 20틱 이상 정지해 있으며, 보류 명령이 없고, 중대들이 제대별 반경(대대 15 km ~ 집단군 1,200 km) 안에 모여 있고, 적이 반경+120 km 안에 없을 때
- 분해 조건: 집계된 하위 부대를 지정한 명령이 들어오거나, 적이 반경+60 km 안에 들어올 때
- 집계 가능한 상태: 위치(대표 위치+상대 위치), 이동 목표, 보급(이동 중 소모, 정지 중 회복, 중대 수에 비례). 복원할 때 증감분은 감소면 현재량, 증가면 남은 용량에 비례해 나누고, 정수 나머지는 부대 ID 순서로 처리한다

## 아직 구현하지 않은 것

- 전투, 지형에 따른 이동 비용(현재는 직선 이동이며 목적지만 육지인지 확인), 지역(행정 구역) 폴리곤
- 지형 표현: 폴리곤 원본을 기준 격자로 래스터화한 뒤 마칭 스퀘어로 다시 폴리곤화한다. 그래서 공유 경계는 같은 표본을 쓰는 방식으로 일치시켰고, 서로 다른 LOD가 맞닿는 곳은 공통 분할점 대신 거친 LOD를 아래에 깔고 덮어 그리는 방식으로 처리했다
- APP-6 판본 고정과 정식 심볼 자산: 현재는 프레임, 기능 표시, 제대 표지를 직접 그린다. 심볼 키 텍스처 캐시도 아직 없다
- 병렬 틱 처리 (지금은 단일 스레드에서 계측까지만 했다)
