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

`cmake -S . -B build -DSECUROSERV_BUILD_ML_TOOLS=ON` also builds the data tools and the ML tools:

| Program | Source | Run it as |
|---|---|---|
| `csv_check` | `src/Day1Folder/main.cpp` | `csv_check file.csv`: checks every row has as many values as the header |
| `datatype` | `src/Day2Folder/datatype.cpp` | `datatype file.csv`: counts integers, decimals, text, empty, NaN, Infinity per column |
| `clean_data` | `src/Day3Folder/CleanData.cpp` | `clean_data in.csv out.csv`: makes a train.csv-style file |
| `ml_train` | `ml/model_loader.cpp` | needs XGBoost, and `train.csv` + `VALIDATE.csv` in the current folder |

### Run the tests

```bash
ctest --test-dir build --output-on-failure    # runs test_auth, test_flowfilter and test_metrics
```

### Extra options

| Option | What it does |
|---|---|
| `--skip-login` | Goes straight to the main window (development only) |
| `--select-flagged` | Starts on the Network explorer with the busiest red connection selected |
| `--network` | Starts on the Network explorer tab instead of the Dashboard |
| `--filter-class <0-5>` | Starts filtered to one predicted class (numbers in `AttackClasses.h`) |
| `--filter-protocol <n>` | Starts filtered to one protocol (6 = TCP, 17 = UDP, 1 = ICMP) |
| `--filter-time HH:MM-HH:MM` | Starts filtered to a time window |
| `--size WxH` | Window size, e.g. `1360x1560` to capture the whole dashboard |
| `--screenshot file.png` | Saves a picture of the main window and quits (skips sign-in) |
| `--login-screenshot file.png [--create]` | Saves a picture of the sign-in (or create-account) window and quits |

## Presenting the project

1. Build once in **Release** (Qt Creator: choose Release in the bottom-left kit selector; command line:
   `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release` then `cmake --build build`).
2. Run **`SecuroServ.exe`** from the build folder (the program made from `src/main.cpp`). Run
   `windeployqt SecuroServ.exe` once if it has to start outside Qt Creator.
3. Sign in, or use **Create an account** with a `@giki.edu.pk` address before the talk.
4. Show the **Dashboard** (click a bar to filter), then **Network explorer** (click a red connection).
5. For the website, open **`web/login.html`** in Chrome or Edge (internet needed for the 3D scene and
   fonts). "Skip sign-in" shows only the landing page.

## What is on screen

| Area | Class | File |
|---|---|---|
| Header with logo and four counters (for the flows shown) | `HeaderBar` | `src/gui/HeaderBar.cpp` |
| Filter bar: active filters, "Predicted attacks only", Clear filters | `MainWindow` | `src/gui/MainWindow.cpp` |
| **Dashboard tab**: score cards, timeline, predicted-class / protocol / endpoint charts, confusion matrix | `DashboardPage` | `src/gui/DashboardPage.cpp` |
| Chart widgets (bar chart, timeline, confusion matrix), drawn with QPainter | `BarChart`, `TimelineChart`, `ConfusionMatrixView` | `src/gui/Charts.cpp` |
| **Network explorer tab**: graph (ring layout, zoom, pan, drag nodes, protocol menu and labels) | `NetworkGraph`, `NodeItem`, `EdgeItem` | `src/gui/NetworkGraph.cpp`, `NodeItem.cpp`, `EdgeItem.cpp` |
| Details of the selection, or model scores when nothing is selected | `DetailsPanel` | `src/gui/DetailsPanel.cpp` |
| Flow records with predicted class, confidence and P(attack) (QTableView + a small model that only holds flow ids) | `FlowTable`, `FlowTableModel` | `src/gui/FlowTable.cpp` |
| Window, menus, tabs, filter and wiring | `MainWindow` | `src/gui/MainWindow.cpp` |
| Attack classes, filter, metrics (plain C++, unit-tested) | `attack::`, `FlowFilter`, `Confusion` | `include/common/`, `src/common/FlowFilter.cpp` |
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
  accounts in that browser's `localStorage` only. The site opens on the sign-in page. A successful sign-in sets a
  session for the tab and goes on to the landing page, or to the page the visitor asked for (`?next=`).
  **Skip sign-in** continues as a guest: guests see the landing page only, with no feature buttons, and any link
  or address for another page leads back to the sign-in page, which names the page that needs an account.
  The check runs in `transitions.js` (loaded first on every page); header and locked links are in `site.js`.
- Wrong email and wrong password give the same message, so the screen doesn't reveal who has an account.
- Both are prototypes. A real deployment would check accounts on a server (for example the university's single
  sign-on) instead of a local file or the browser. Both screens tell users not to reuse their GIKI portal password.

Visual rules from the brief are built in:

- A red edge means the model predicted an attack class for one or more of its flows. The edge label
  shows the main attack type and "x/n" (e.g. "Hulk 58/64"), and the panel repeats that red is not confirmation.
- Line width = number of flows; node size = flows involving that endpoint; line style = protocol
  (TCP solid, UDP dashed, ICMP dotted, other dash-dot). Hover or click a connection to see its protocol,
  or tick "Protocol labels" to show it on every connection.
- Each flow shows its predicted class, the model's confidence in it, and P(attack) = 1 − P(BENIGN).
  Model settings and per-class recall are in the model overview, which appears when nothing is selected.
- One filter drives everything: clicking a dashboard chart (class, protocol, time window, matrix cell),
  the protocol menu above the graph, or "Predicted attacks only" changes the header counters, graph,
  details and table together. Clicking the same bar again removes that filter.
- Direction is kept: the details panel shows flows A → B and B → A separately.

## Connecting the real modules

All of it happens in `MainWindow::openCsv()` (`src/gui/MainWindow.cpp`). It has a commented
block showing the three calls:

```cpp
auto flows       = loadFlows(path.toStdString());          // src/data/CsvReader.cpp
auto predictions = predictFlows(model, flows);              // XGBoost model in ml/: one probability per class
setData(std::move(flows), std::move(predictions), describeModel(model), QFileInfo(path).fileName());
```

Requirements for those functions, so the GUI can use their output unchanged:

- `FlowRecord::id` must equal the record's position in the vector (0, 1, 2 …).
- `predictions[i]` must be the prediction for `flows[i]`: copy the six probabilities from
  `XGBoosterPredictFromDMatrix` (shape N × 6) into `probabilities`, then call `pickClass()`.
- The class order must match `include/common/AttackClasses.h` (0 BENIGN, 1 DoS Hulk, 2 DoS GoldenEye,
  3 DoS slowloris, 4 DoS Slowhttptest, 5 Heartbleed).
- `describeModel()` fills `ModelInfo` (rounds, depth, learning rate, feature importance).
- `setData()` calls `prepareFlows()` once, which fills `FlowRecord::minute` and `FlowRecord::labelClass`
  from the timestamp and label text; filters and charts use those numbers.
- The graph is rebuilt from the ids of the filtered flows on every filter change (`MainWindow::applyFilter`,
  using `demo::buildGraph(flows, predictions, ids)` for now); a real flow processor must fill
  `protocolFlows` and `classFlows` too. The graph draws at most the 60 busiest endpoints
  (`NetworkGraph::kMaxNodes`) and says how many it left out; details and table cover every flow.

Then add the new `.cpp` files to `GUI_SOURCES` in `CMakeLists.txt` and replace the
model-overview numbers with `ModelEvaluator` results from the held-out test set.

Tested with the full `data/train.csv` (692,703 flows, 9,015 endpoints): loading into the app takes
about 0.27 s and a filter click 0.04–0.15 s, using about 340 MB (Release build). The CSV reader must
call `prepareFlows()` once (as `setData` does): it fills each flow's minute, label class and endpoint
numbers, which the filters, graph and dashboard use instead of re-reading text. Reading a CSV that size
takes about a second, so the CSV reader can run on the main thread at first; move it to a background
thread if larger files are used.

## Project webpage (`web/`)

| File | What it is |
|---|---|
| `index.html` | Landing page: Three.js (r128, cdnjs) 3D globe, the desktop app, an interactive gradient-boosting demo, scope, and links to the six feature pages |
| `dashboard.html` | **Dashboard** — the whole week on one screen: drag across the timeline or click any bar (predicted type, protocol, device, confidence band) or matrix cell, and every other view and the flow table follow; filters show as removable chips |
| `traffic.html` | **Device traffic** — pick a device and day; packets sent (up) and received (down) over time with the flagged share in red, busiest peers, services |
| `connections.html` | **Device connections** — network graph: internal devices on a ring, outside services and attacker addresses in columns; links coloured by how many of their flows were flagged and styled by protocol (TCP solid, UDP dashed, ICMP dotted); protocol filter and labels; click a device or link for details, including the attack types predicted. Accepts `?proto=UDP` and `?ip=…` in the address |
| `intrusions.html` | **Intrusion types** — DoS / TCP flooding, port scan, password brute force, web attack, botnet, infiltration, Heartbleed: week timeline, type cards with how much the model caught, full label table with how often the model named the right type and its most common wrong answer |
| `brute-force.html` | **Brute force and web attacks** — FTP/SSH password guessing against web login brute force, XSS and SQL injection: attempts per minute, how each looks in flow data, sample flows |
| `confidence.html` | **Model confidence** — how sure the model was (right answers vs wrong ones), a "trust above" slider showing how many flows would go to a person, a confusion matrix by kind of attack (click a cell to see those flows with their top three class probabilities), and a per-label table |
| `login.html` | Sign-in page described above |
| `site.css`, `site.js` | Shared styles, header (one button per feature page, plus Sign in / Sign out; folds into a "Features" menu on narrow screens) and footer |
| `transitions.css`, `transitions.js` | **Page transitions** on every page: the header stays in place, the page slides left or right (by page order, or by history for the Back/Forward buttons), the highlighted feature button glides to the new one; links within a page scroll smoothly; pages are prefetched on hover. Uses cross-document View Transitions (Chrome/Edge 126+, Safari 18.2+); other browsers get a short fade; off when the system asks for reduced motion. `transitions.js` must load in `<head>` without `async`/`defer` |
| `data.js` | **Sample data** used by the feature pages: about 3,500 generated flows over the CIC-IDS2017 capture week (3–7 July 2017), same victim network, attacker addresses and attack schedule, with simulated multi-class predictions (predicted class, confidence, top three probabilities) |
| `logo.svg` | Logo |

The feature pages read everything from `window.SS` in `data.js` (`flows`, `devices`, `cats`, `days`).
To show real results, replace `data.js` with a file in the same shape exported from the app
(one object per flow: `day`, `t` (minutes since midnight), `src`, `dst`, `sport`, `dport`, `proto`
(`TCP`/`UDP`/`ICMP`), `fwd`, `bwd`, `bytes`, `dur`, `label`, `predLabel`, `conf`, `probs` (top three
`[class, probability]`), `score` (P(attack)), `pred` (predicted class is not BENIGN)).

**Intrusion type:** the model is multi-class, so the pages show the type it predicts next to the
dataset's label. The simulated model in `data.js` knows every label in the sample week; the team's
trained model currently knows the six Wednesday classes (see `AttackClasses.h`), so the other attack
types need more training data before the real model can name them.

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
