# SecuroServ — Front end

This covers the Qt Widgets desktop interface and the project webpage in `web/`.
The data reader, flow processor and gradient-boosting classifier are not connected yet; the app
runs on built-in demo data until they are.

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

The app opens on a sign-in window. Use **Create an account** with a `@giki.edu.pk` address.

For a classroom demo you can have a first account created automatically by setting two environment
variables before starting the app (it is only added when no accounts exist yet):

```bash
# Windows (Command Prompt):  set SECUROSERV_DEMO_EMAIL=...   and   set SECUROSERV_DEMO_PASSWORD=...
# Linux / macOS:
export SECUROSERV_DEMO_EMAIL="your.demo@giki.edu.pk"
export SECUROSERV_DEMO_PASSWORD="<a password that meets the rules>"
```

Never write a login into the code or docs: GitGuardian checks every pull request for passwords in
the source and fails the check if it finds one. Tests generate their passwords at run time
(`makePassword()` in `tests/auth/test_auth.cpp`).

### Command-line tools

`cmake -S . -B build -DSECUROSERV_BUILD_ML_TOOLS=ON` also builds `csv_check` (the Day 1 CSV
consistency check in `src/Day1Folder/main.cpp`; run `csv_check path/to/file.csv`, default `data/monday.csv`) and the ML tools in `ml/`
(`ml_train` needs XGBoost).

### Run the tests

```bash
ctest --test-dir build --output-on-failure    # runs tests/auth/test_auth.cpp
```

### Extra options

| Option | What it does |
|---|---|
| `--skip-login` | Goes straight to the main window (development only) |
| `--select-flagged` | Starts with the busiest red connection selected |
| `--screenshot file.png` | Saves a picture of the main window and quits (skips sign-in) |
| `--login-screenshot file.png [--create]` | Saves a picture of the sign-in (or create-account) window and quits |

## What is on screen

| Area | Class | File |
|---|---|---|
| Header with logo and four counters | `Dashboard` | `src/gui/Dashboard.cpp` |
| Network graph (ring layout, zoom, pan, drag nodes) | `NetworkGraph`, `NodeItem`, `EdgeItem` | `src/gui/NetworkGraph.cpp`, `NodeItem.cpp`, `EdgeItem.cpp` |
| Details of the selection, or model scores when nothing is selected | `DetailsPanel` | `src/gui/DetailsPanel.cpp` |
| Flow records with prediction and attack score | `FlowTable` | `src/gui/FlowTable.cpp` |
| Window, menus and wiring | `MainWindow` | `src/gui/MainWindow.cpp` |
| Made-up data for now | `demo::` functions | `src/gui/DemoData.cpp` |
| Colours and fonts | Qt Style Sheet | `resources/styles/theme.qss` |
| Logo | `securoServLogo()` (drawn in code; same shape as `web/logo.svg`) | `src/gui/Logo.cpp` |

## Sign-in (desktop and web)

| Check | Rule | Where |
|---|---|---|
| Email domain | Only `@giki.edu.pk`, exact match (`students.giki.edu.pk` is refused). Edit `allowedEmailDomains()` to change it | `src/auth/AuthRules.cpp` |
| Email format | Letters, digits and `. _ % + -` before the @; no leading/trailing or double dots | same |
| Password | 10+ characters, upper case, lower case, number, symbol, no spaces, must not contain the email name; shown as a live checklist | same |
| Lockout | 5 wrong passwords in a row lock that account for 5 minutes, with a countdown; a warning appears when 2 and 1 attempts are left | `src/auth/UserStore.cpp` |
| Remember me | Saves the last email (never the password) and pre-fills it | `LoginDialog` (QSettings) / `login.html` (localStorage) |
| Create account | Name, allowed email, password rules, matching confirmation, refuses an email that already has an account | both |

How accounts are kept:

- **Desktop:** `users.json` in the app data folder (`%APPDATA%/SecuroServ Team/SecuroServ/` on Windows,
  `~/.local/share/SecuroServ Team/SecuroServ/` on Linux). Each account has a random 16-byte salt and a
  PBKDF2-HMAC-SHA256 hash (100,000 iterations, via `QPasswordDigestor` from Qt Network). Passwords are never stored.
- **Web (`web/login.html`):** the same rules in JavaScript, hashing with the browser's Web Crypto PBKDF2,
  accounts in that browser's `localStorage` only. A successful sign-in sets a session for the tab and returns to
  `index.html`, which then shows the name and a Sign out button.
- Wrong email and wrong password give the same message, so the screen doesn't reveal who has an account.
- Both are prototypes. A real deployment would check accounts on a server (for example the university's single
  sign-on) instead of a local file or the browser. Both screens tell users not to reuse their GIKI portal password.

Visual rules from the brief are built in:

- A red edge means one or more of its flows was classified ATTACK. The edge label and details always
  show "x of n flagged", and the panel repeats that red is not confirmation.
- Line width = number of flows; node size = flows involving that endpoint.
- Each flow shows an attack score from 0 to 1 (two decimals), called a score rather than a probability.
  The threshold and model settings are in the model overview, which appears when nothing is selected.
- Direction is kept: the details panel shows flows A → B and B → A separately.

## Connecting the real modules

All of it happens in `MainWindow::openCsv()` (`src/gui/MainWindow.cpp`). It has a commented
block showing the three calls:

```cpp
auto flows       = loadFlows(path.toStdString());          // src/data/CsvReader.cpp
auto predictions = predictFlows(model, flows);              // XGBoost model in ml/ (interface to be agreed)
auto graph       = buildNetworkGraph(flows, predictions);   // src/data/FlowProcessor.cpp
setData(std::move(flows), std::move(predictions), std::move(graph),
        describeModel(model), QFileInfo(path).fileName());
```

Requirements for those functions, so the GUI can use their output unchanged:

- `FlowRecord::id` must equal the record's position in the vector (0, 1, 2 …).
- `predictions[i]` must be the prediction for `flows[i]`, with `attackScore` from 0 to 1 and
  `predictedAttack == (attackScore >= threshold)`.
- `describeModel()` fills `ModelInfo` (trees, depth, learning rate, threshold, feature importance).
- The ML team's model is XGBoost multi-class (`ml/README.md`): it returns a probability per class, so
  `Prediction` will grow a class and per-class probabilities once the class list is agreed.
- `EdgeSummary::predictedAttackFlows` and `NodeData::flaggedFlows` are filled after predictions
  exist (see `demo::buildGraph` for a working example).

Then add the new `.cpp` files to `GUI_SOURCES` in `CMakeLists.txt` and replace the
model-overview numbers with `ModelEvaluator` results from the held-out test set.

For full-size CIC-IDS2017 files (hundreds of thousands of rows), swap `QTableWidget` in
`FlowTable` for `QTableView` with a `QAbstractTableModel`, and consider loading in a
background thread so the window stays responsive.

## Project webpage (`web/`)

| File | What it is |
|---|---|
| `index.html` | Landing page: Three.js (r128, cdnjs) 3D globe, the desktop app, an interactive gradient-boosting demo, scope, and links to the five feature pages |
| `traffic.html` | **Device traffic** — pick a device and day; packets sent (up) and received (down) over time with the flagged share in red, busiest peers, services |
| `connections.html` | **Device connections** — network graph: internal devices on a ring, outside services and attacker addresses in columns; links coloured by how many of their flows were flagged; click a device or link for details |
| `intrusions.html` | **Intrusion types** — DoS / TCP flooding, port scan, password brute force, web attack, botnet, infiltration, Heartbleed: week timeline, type cards with how much the model caught, full label table |
| `brute-force.html` | **Brute force and web attacks** — FTP/SSH password guessing against web login brute force, XSS and SQL injection: attempts per minute, how each looks in flow data, sample flows |
| `confidence.html` | **Model confidence** — score histograms for benign flows and real attacks, live threshold slider updating precision, recall, F1 and the confusion matrix, confidence bands, average score per attack |
| `login.html` | Sign-in page described above |
| `site.css`, `site.js` | Shared styles, header (one button per feature page, plus Sign in / Sign out; folds into a "Features" menu on narrow screens) and footer |
| `transitions.css`, `transitions.js` | **Page transitions** on every page: the header stays in place, the page slides left or right (by page order, or by history for the Back/Forward buttons), the highlighted feature button glides to the new one; links within a page scroll smoothly; pages are prefetched on hover. Uses cross-document View Transitions (Chrome/Edge 126+, Safari 18.2+); other browsers get a short fade; off when the system asks for reduced motion. `transitions.js` must load in `<head>` without `async`/`defer` |
| `data.js` | **Sample data** used by the feature pages: about 3,500 generated flows over the CIC-IDS2017 capture week (3–7 July 2017), same victim network, attacker addresses and attack schedule, with simulated attack scores |
| `logo.svg` | Logo |

The feature pages read everything from `window.SS` in `data.js` (`flows`, `devices`, `cats`, `days`).
To show real results, replace `data.js` with a file in the same shape exported from the app
(one object per flow: `day`, `t` (minutes since midnight), `src`, `dst`, `sport`, `dport`, `proto`,
`fwd`, `bwd`, `bytes`, `dur`, `label`, `score`, `pred`).

**Intrusion type:** the gradient-boosting model is binary (ATTACK or not). The type shown on the
Intrusion types and Brute force pages comes from the dataset's own labels. Naming the type for new,
unlabelled traffic would need a multi-class model (one set of trees per type).

Open the site through a local server so the shared files load:

```bash
cd web && python -m http.server 8000   # then open http://localhost:8000
```

It can be hosted for free with GitHub Pages (Settings › Pages › deploy from branch, folder `/web`
is not offered directly, so either move it to `/docs` or use a small Pages workflow).

## Housekeeping

- Real `.h` headers replaced the old empty `.html` placeholders; `theme.css` became `theme.qss`.
- Removed files that had no use yet: the empty `.cpp` placeholders in `src/data`, `src/ml`,
  `tests/data` and `tests/ml`, the empty `.html` headers in `include/data` and `include/ml`, the
  wxWidgets stub `tests/integration/test_pipeline.cpp`, the empty `icons.txt` / `image.txt`, the old
  NetCanvas copy of the brief in `data/README.md`, and `include/ml/GradientBoosting.h` (a hand-written
  model interface that the XGBoost approach in `ml/` replaces). Create files again when there is code
  to put in them; everything removed is still in git history.
- The landing page no longer shows an app screenshot.
