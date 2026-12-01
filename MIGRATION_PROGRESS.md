# Avionix modernization — progress

Integration branch: `qt6-migration` (child PRs target it; final PR `qt6-migration` → `main`).

| Track | Scope | Owner | Status | PR |
|---|---|---|---|---|
| P0 | CMake (Qt5/Qt6 via `AVIONIX_QT_MAJOR`), C++17, CI Linux+Windows, core contracts, captures | leader | done | — |
| T1 | `TelemetryParser` + parser unit tests on captures; `Process_message` delegates to it | child | pending | |
| T2 | `SerialSource`, `FakeSource`, `SessionLogger` + tests | child | pending | |
| T3 | Qt6 port: vendored QCustomPlot/gauge/FlatTabWidget, deprecated APIs, high-DPI, Qt6 default | child | pending | |
| T4 | Settings consolidation (drop `settingsform`), `QSettings` persistence | child | pending | |
| T5 | Themes: `style.qss` variants + `ThemeManager` | child | pending | |
| T6 | `TelemetryPublisher` (WebSocket) fed by `TelemetryModel` | child | pending | |
| W2 | `MainWindow` view-only wiring, `mainwindow.ui` / dock panels, `--replay` | leader | pending | |
| F | Qt6-only CMake, remove `Avionix.pro`/`.pri`, E2E + report | leader | done (E2E pending) | |

## Shared contracts (Phase 0)

- `src/core/telemetrysample.h` — protocol constants, `Telemetry::Sensor` (0x01–0x0f; errors = id + 0x10), sensor table, `TelemetrySample` (one decoded frame, optional fields) and `TelemetrySnapshot` (merged latest state).
- `src/core/telemetrymodel.h` — thread-safe `TelemetryModel` (`apply(sample)`, `snapshot()`, `updated(snapshot, sample)`), replaces `QMap<char,float>` + `m_mtx`.
- `src/core/telemetrysource.h` — abstract `TelemetrySource` (`start/stop`, `bytesReceived(chunk)`).
- `src/core/capturefile.h` — `*.avcap` recorded serial captures; `tools/gen_capture.py` regenerates `tests/data/*.avcap`.
- Build: every `src/core/*.cpp` goes into `avionix_core`; every `tests/tst_*.cpp` becomes a CTest QtTest.

## Wave 1 + 2 status (leader)

- T1 parser (#4), T2 sources/logger (#2), T4 settings (#1), T5 themes (#6), T6 publisher (#3): merged.
- Wave 2: `Process_message` removed; `TelemetryPipeline` (core, worker thread) feeds `TelemetryModel`.
  `MainWindow` is view-only wiring: `GaugePanel` (gaugepanel.ui), `PlotPanel`, `SensorErrorTable::setSnapshot`,
  menus/actions + dockable "Session" panel in mainwindow.ui, `SerialSource`/`FakeSource` replay,
  `SessionLogger`, `TelemetryPublisher`, `ThemeManager`, `AppSettings` (window state, theme, paths, publisher).
- CLI: `Avionix --replay <file.avcap> [--speed N] [--loop] [--settings <ini>] [--theme <name>]`.

- T3 Qt6 port (#5) merged. Final: CMake/CI are Qt6-only (Qt >= 6.2), Qt5 fallbacks removed, `src/Avionix.pro` and `FlatTabWidget.pri` deleted.
