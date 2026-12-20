# SecuroServ — Front end

This covers the Qt Widgets desktop interface and the project webpage in `web/`.
The app starts on built-in demo data. **File › Open flow CSV…** loads a real CIC-IDS2017 file and
shows the team's trained XGBoost model's predictions for every flow (see "How real data gets in").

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

The data tools are built with the app by default (`SECUROSERV_BUILD_DATA_TOOLS`, ON), into the same
folder as `SecuroServ.exe`, so the app's **Tools** menu can run them. `-DSECUROSERV_BUILD_ML_TOOLS=ON`
also builds the two ML tools, which need the XGBoost library:

| Program | Source | Run it as |
|---|---|---|
| `csv_check` | `src/Day1Folder/main.cpp` | `csv_check file.csv`: checks every row has as many values as the header |
| `datatype` | `src/Day2Folder/datatype.cpp` | `datatype file.csv`: counts integers, decimals, text, empty, NaN, Infinity per column |
| `clean_data` | `src/Day3Folder/CleanData.cpp` | `clean_data in.csv out.csv`: makes a train.csv-style file |
| `ml_train` | `ml/model_loader.cpp` | trains the six-class model (needs XGBoost): `ml_train none 100 5 0.5 model.json train.csv val.csv` with headerless 65-feature CSVs; run it in `ml/` (it reads `round_class_eval_config.json`) |
| `ml_test` | `ml/model_test.cpp` | runs a saved model on a headerless 65-feature CSV (needs XGBoost) |

### Run the tests

```bash
ctest --test-dir build --output-on-failure    # runs test_auth, test_flowfilter, test_metrics and test_treemodel
```

### Extra options

| Option | What it does |
|---|---|
| `--csv <file.csv>` | Opens a CIC-IDS2017 flow CSV on start instead of the demo data |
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
4. **File › Open flow CSV…** and pick a CIC-IDS2017 file, e.g. `Wednesday-workingHours.pcap_ISCX.csv`
   (DoS attacks) or `Tuesday-WorkingHours.pcap_ISCX.csv` (FTP/SSH password attacks). Opening it before
   the talk saves the few seconds of loading. Monday is all benign traffic.
5. Show the **Dashboard** (accuracy against the file's labels; click a bar to filter), then the
   **Network explorer** (click a red connection).
6. **File › Export results for the website…** saves `web/real_data.js`; say yes to open the website, or
   use **Help › Open project website**. The feature pages now show the opened file's flows and the
   model's predictions, under a red "Real results" banner.
7. **Tools** runs the backend programs on the opened CSV (row check, value types, CleanData) and the
   tests, and shows their output in a window.

The website can also be opened on its own: double-click **`web/login.html`** (Chrome or Edge; internet
needed for the 3D scene and fonts). "Skip sign-in" shows only the landing page.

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
| Window, menus, tabs, filter and wiring; Tools menu and website export | `MainWindow` | `src/gui/MainWindow.cpp` |
| Writes `web/real_data.js` for the website (plain C++) | `writeWebData()` | `src/common/WebExport.cpp` |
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
  shows the main attack type and "x/n" (e.g. "DoS/DDoS 58/64"), and the panel repeats that red is not confirmation.
- Line width = number of flows; node size = flows involving that endpoint; line style = protocol
  (TCP solid, UDP dashed, ICMP dotted, other dash-dot). Hover or click a connection to see its protocol,
  or tick "Protocol labels" to show it on every connection.
- Each flow shows its predicted class, the model's confidence in it, and P(attack) = 1 − P(BENIGN).
  Model settings and per-class recall are in the model overview, which appears when nothing is selected.
- One filter drives everything: clicking a dashboard chart (class, protocol, time window, matrix cell),
  the protocol menu above the graph, or "Predicted attacks only" changes the header counters, graph,
  details and table together. Clicking the same bar again removes that filter.
- Direction is kept: the details panel shows flows A → B and B → A separately.

## How real data gets in

**File › Open flow CSV…** (or `--csv file.csv` on the command line) calls `MainWindow::openCsvFile()`:

1. The trained model is built into the app: `ml/model_100_rounds.json` is a Qt resource
   (`resources/resources.qrc`), read once by `loadModelFile()` (`src/gui/ModelFile.cpp`) into a
   `TreeModel` (`include/common/TreeModel.h`): 600 trees, 100 rounds × 6 classes, depth 5.
2. `readFlowCsv()` (`src/common/FlowCsv.cpp`) reads a CIC-IDS2017 file from
   `GeneratedLabelledFlows/TrafficLabelling` in 1 MB blocks. Columns are found by name; it needs
   Source IP, Destination IP and the model's 65 input columns (`modelFeatureNames()`), and skips
   blank rows and rows with the wrong number of values. NaN, Infinity and empty values are "missing".
3. Each flow's 65 inputs go to a `BatchPredictor`, which runs the model on background threads while
   the file is still being read. The app walks the trees itself, so it needs no XGBoost library.
4. `setData()` shows the flows with their six probabilities; `prepareFlows()` groups the file's
   original labels into the six classes (`attack::classIndex`, e.g. DoS Hulk → DoS_DDoS,
   SSH-Patator → BruteForce; Infiltration has no class and is left out of the scores).

Checked on 20 Dec 2026 against XGBoost itself: on all 692,703 Wednesday flows the app picks the same
class, and every probability is within 0.000001. On that file the model is 99.9% correct
(the dashboard shows the same). Requirements that still hold for anything else feeding `setData`:

- `FlowRecord::id` must equal the record's position in the vector (0, 1, 2 …) and `predictions[i]`
  must belong to `flows[i]`; if the counts differ, `setData` keeps only the flows with a prediction.
- The class order must match `include/common/AttackClasses.h` (0 BENIGN, 1 DoS_DDoS, 2 PortScan,
  3 BruteForce, 4 WebAttack, 5 Bot) — the model's output order.
- The graph draws at most the 60 busiest endpoints (`NetworkGraph::kMaxNodes`) and says how many it
  left out; details and table cover every flow.

To use a newly trained model, replace `ml/model_100_rounds.json` (same 65 inputs and 6 classes) and
rebuild.

Speed (Release build, 2-core test machine): opening the full Wednesday file (692,703 flows, 296 MB)
takes about 5 s including the model, and uses about 370 MB; more processor cores make the model part
faster. A filter click then takes 0.04–0.15 s. `prepareFlows()` fills each flow's minute, label class
and endpoint numbers once, so filters, graph and dashboard don't re-read text.

## One program: app, website and tools

You only start `SecuroServ.exe`. Everything else is reached from its menus.

| Menu | What it does | Code |
|---|---|---|
| **File › Export results for the website…** | Writes the opened file's flows and the model's predictions to `web/real_data.js` (at most 20,000 flows, spread evenly over each label so rare attacks are kept), then offers to open the website | `MainWindow::exportForWebsite()`, `writeWebData()` |
| **Help › Open project website** | Opens `web/login.html` in the default browser | `MainWindow::openWebsite()` |
| **Tools › Check rows and columns** | Runs `csv_check` on the opened CSV | `MainWindow::runCsvCheck()` |
| **Tools › Value types per column** | Runs `datatype` on the opened CSV | `MainWindow::runDatatype()` |
| **Tools › Clean for training…** | Asks where to save, then runs `clean_data` on the opened CSV | `MainWindow::runCleanData()` |
| **Tools › Run the tests** | Runs the four test programs one after another | `MainWindow::runTests()` |

The Tools menu looks for the programs next to `SecuroServ.exe` (they are built there), runs them with
`QProcess` and shows their output, line by line, in a window. If one is missing it says which and to
rebuild. The menu items that need a CSV ask you to open one first (the demo data has no file).

The app finds the project folder by walking up from `SecuroServ.exe` until it finds
`web/login.html` (e.g. from `build/` or `build/Desktop_Qt_6_…-Release/`).

**How the website reads the export:** every feature page loads `real_data.js` just before `data.js`.
If the file is there it sets `window.SS_REAL`, and `data.js` builds the flows from it instead of
making up the sample week. It is a plain `<script>`, so it works when the page is opened by
double-click (no server). Delete `web/real_data.js` to go back to the sample. It is in `.gitignore`,
so an export is never committed. The brute-force page needs Tuesday or Thursday-morning data (it says
so if the file has none).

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
| `data.js` | **Data** for the feature pages: the real flows from `real_data.js` if the app exported one, otherwise about 3,500 generated sample flows over the CIC-IDS2017 capture week (3–7 July 2017), same victim network, attacker addresses and attack schedule, with simulated multi-class predictions (predicted class, confidence, top three probabilities) |
| `real_data.js` | Written by the app (**File › Export results for the website**); not in the repository |
| `logo.svg` | Logo |

The feature pages read everything from `window.SS` in `data.js` (`flows`, `devices`, `cats`, `days`).
Each flow has `day`, `t` (minutes since midnight), `src`, `dst`, `sport`, `dport`, `proto`
(`TCP`/`UDP`/`ICMP`), `fwd`, `bwd`, `bytes`, `dur`, `label`, `predLabel`, `conf`, `probs` (top three
`[class, probability]`), `score` (P(attack)) and `pred` (predicted class is not BENIGN). Real flows
also keep `orig`, the file's own label (e.g. `SSH-Patator`), because `label` is then the model's
class (e.g. `BruteForce`). `real_data.js` stores each flow as one array in that order to keep the
file small (about 3 MB for 20,000 flows).

**Intrusion type:** the model is multi-class, so the pages show the type it predicts next to the
dataset's label. The simulated model in `data.js` knows every label in the sample week; the team's
trained model currently knows the six Wednesday classes (see `AttackClasses.h`), so the other attack
types need more training data before the real model can name them.

Double-clicking `web/login.html` works. A local server works too:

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
