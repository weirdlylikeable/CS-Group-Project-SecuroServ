# SecuroServ — Front end

This covers the Qt Widgets desktop interface and the project webpage in `web/`.
The data reader, flow processor and KNN classifier are not connected yet; the app
runs on built-in demo data until they are.

![SecuroServ desktop app](../web/app-screenshot.webp)

## Build and run

### Windows (Qt Creator — easiest)

1. Install Qt 6 with the **Qt Online Installer**. Under Qt 6.x tick one kit:
   **MinGW 64-bit** (simplest; the installer also offers the matching MinGW compiler under
   *Developer and Designer Tools*) or **MSVC 2019/2022 64-bit** (needs Visual Studio's C++ workload).
   Qt Creator and CMake are installed with it.
2. Qt Creator → **File › Open File or Project** → pick `CMakeLists.txt` in the repo root.
3. Choose the kit you installed, click **Configure Project**, then the green **Run** button.

To give the `.exe` to someone without Qt installed, run `windeployqt SecuroServ.exe` from the
Qt command prompt in the build folder. It copies the Qt DLLs next to the program.

### Linux / command line

```bash
# Ubuntu / Debian: sudo apt install qt6-base-dev cmake g++
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/SecuroServ
```

Tested here with Qt 6.4 and GCC 13; any Qt 6.4 or newer should work.

### Extra options

| Option | What it does |
|---|---|
| `--select-flagged` | Starts with the busiest red connection selected |
| `--screenshot file.png` | Saves a picture of the window and quits (useful for reports) |

## What is on screen

| Area | Class | File |
|---|---|---|
| Header with logo and four counters | `Dashboard` | `src/gui/Dashboard.cpp` |
| Network graph (ring layout, zoom, pan, drag nodes) | `NetworkGraph`, `NodeItem`, `EdgeItem` | `src/gui/NetworkGraph.cpp`, `NodeItem.cpp`, `EdgeItem.cpp` |
| Details of the selection, or model scores when nothing is selected | `DetailsPanel` | `src/gui/DetailsPanel.cpp` |
| Flow records with prediction and KNN vote | `FlowTable` | `src/gui/FlowTable.cpp` |
| Window, menus and wiring | `MainWindow` | `src/gui/MainWindow.cpp` |
| Made-up data for now | `demo::` functions | `src/gui/DemoData.cpp` |
| Colours and fonts | Qt Style Sheet | `resources/styles/theme.qss` |
| Logo | `securoServLogo()` and `logo.svg` | `src/gui/Logo.cpp`, `resources/images/logo.svg` |

Visual rules from the brief are built in:

- A red edge means one or more of its flows was classified ATTACK. The edge label and details always
  show "x of n flagged", and the panel repeats that red is not confirmation.
- Line width = number of flows; node size = flows involving that endpoint.
- Votes are shown as "4 of 5", never as a percentage.
- Direction is kept: the details panel shows flows A → B and B → A separately.

## Connecting the real modules

All of it happens in `MainWindow::openCsv()` (`src/gui/MainWindow.cpp`). It has a commented
block showing the three calls:

```cpp
auto flows       = loadFlows(path.toStdString());   // src/data/CsvReader.cpp
auto graph       = buildNetworkGraph(flows);         // src/data/FlowProcessor.cpp
auto predictions = predictFlows(flows);              // src/ml/KnnClassifier.cpp
setData(std::move(flows), std::move(predictions), std::move(graph), QFileInfo(path).fileName());
```

Requirements for those functions, so the GUI can use their output unchanged:

- `FlowRecord::id` must equal the record's position in the vector (0, 1, 2 …).
- `predictions[i]` must be the prediction for `flows[i]`.
- `EdgeSummary::predictedAttackFlows` and `NodeData::flaggedFlows` are filled after predictions
  exist (see `demo::buildGraph` for a working example).

Then add the `.cpp` files to `CMakeLists.txt` (there is a commented list) and replace the
model-overview numbers with `ModelEvaluator` results from the held-out test set.

For full-size CIC-IDS2017 files (hundreds of thousands of rows), swap `QTableWidget` in
`FlowTable` for `QTableView` with a `QAbstractTableModel`, and consider loading in a
background thread so the window stays responsive.

## Project webpage (`web/`)

`web/index.html` is a single page with a Three.js (r128, loaded from cdnjs) 3D globe of endpoints
and red attack arcs, plus sections on the pipeline, the app, a clickable KNN vote demo, scope,
the 26-day plan and tools. It needs `app-screenshot.webp` and `logo.svg` in the same folder.

Open it through a local server so the screenshot and logo load:

```bash
cd web && python -m http.server 8000   # then open http://localhost:8000
```

It can be hosted for free with GitHub Pages (Settings › Pages › deploy from branch, folder `/web`
is not offered directly, so either move it to `/docs` or use a small Pages workflow).

## Housekeeping done in this change

- Headers in `include/common` and `include/gui` were empty `.html` placeholders; they are now real
  `.h` files. The ones in `include/data` and `include/ml` are still `.html` and should be renamed
  to `.h` by whoever writes those modules.
- `resources/styles/theme.css` was renamed to `theme.qss` (Qt's style sheet format).
- Added a root `CMakeLists.txt` and `.gitignore` (build folders and large CSVs stay out of git).
- `tests/integration/test_pipeline.cpp` includes `<wx/wx.h>` (wxWidgets). The project uses Qt, so
  that include should go.
- `data/README.md` and `docs/architecture.md` still use the old name **NetCanvas**.
