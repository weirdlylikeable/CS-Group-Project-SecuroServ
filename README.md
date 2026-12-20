# SecuroServ — Project Transfer Brief

**Purpose:** A cross-platform C++ desktop prototype for exploring recorded network-flow data, visualizing communication relationships, and classifying individual flows with a machine-learning model.

**Status:** Working prototype, handed in on 20 December 2026. The desktop app opens CIC-IDS2017 flow CSVs and shows the team's trained XGBoost model's predictions (six classes, run inside the app); the website presents the project and, after **File › Export results for the website**, shows the same predictions. The app's **Tools** menu runs the data-check programs and the tests. It is an educational prototype, not a production intrusion-detection system. Below is the original project brief, kept for reference.

**Deadline:** 26 days from the team's agreed start date (met: 20 December 2026).

**Team:** Initially four people; three use Windows; two have little or no technical experience; all are willing to contribute about two hours per day. The project must remain finishable by two people if two members withdraw.

**Primary implementation:** C++17, Qt 6, CMake. The machine-learning algorithm must be implemented in C++ rather than delegated to a Python runtime.

---

> **Machine-learning engine:** the XGBoost-based multi-class model (C++ with the XGBoost C API),
> its data tools and training notes are in [`ml/`](ml/README.md). Datasets are in `data/`.

## 1. The idea in one paragraph

SecuroServ reads precomputed network-flow CSV data, identifies unique IP endpoints, aggregates communication relationships between endpoints, and displays the resulting topology in an interactive desktop interface. A C++ machine-learning component classifies individual flows as **BENIGN** or one of five attack types (DoS Hulk, DoS GoldenEye, DoS slowloris, DoS Slowhttptest, Heartbleed) using labelled examples. The graph then highlights connections containing flows flagged by the classifier, while preserving access to the underlying individual records. SecuroServ is an educational investigation prototype, not a production intrusion-detection system and not proof that a host is compromised.

## 2. Why this project

The project combines three meaningful areas of computer science:

1. **Networking and data processing:** IP addresses, ports, protocols, flow records, endpoint relationships and aggregation.
2. **Graphics and visualization:** nodes, edges, graph layouts, interaction, tables and visual encoding using Qt.
3. **Machine learning:** feature selection, preprocessing, gradient-boosted decision trees, train/validation/test evaluation and classification metrics.

It is unconventional in its combination, while still teaching transferable fundamentals: C++ data structures, algorithms, file I/O, modular design, GUI development, numerical computing, testing and build systems.

## 3. Non-negotiable constraints

- 26-day semester deadline.
- Four people at the beginning; project must degrade gracefully to two.
- Three Windows users; Linux support should be maintained for the remaining member if applicable.
- Roughly two hours per person per day. Theoretical maximum is 208 person-hours with four people or 104 with two; actual productive time will be lower due to setup, coordination and debugging.
- Two members are beginners. Give them real, bounded C++ modules and pair them with more experienced members; do not relegate them permanently to documentation.
- The team knows basic C++ and Python OOP, but not necessarily C++ OOP. Start with structs, functions and STL; introduce classes where useful. Do not require advanced inheritance or templates.
- Build and test on all target machines during the first three days.

## 4. Semester MVP — what we are actually building

### Required

1. Load a selected, reasonably sized CIC-IDS2017 flow CSV.
2. Parse and validate records in C++.
3. Represent records using a shared `FlowRecord` structure.
4. Identify unique IP endpoints.
5. Aggregate communication into endpoint-pair summaries while preserving individual flow records and direction.
6. Display endpoints as nodes and communication relationships as edges in Qt Graphics View.
7. Let the user select a node or edge and inspect its details.
8. Implement gradient boosting (boosted decision trees) in C++ to classify individual flow records.
9. Evaluate the classifier using a held-out test set and report precision, recall, F1 and a confusion matrix.
10. Associate predictions with original flows and summarize flagged flows on graph edges.
11. Provide basic tests, documentation and a reproducible demo.

### Explicitly out of scope for the 26-day MVP

- Live packet capture.
- Raw PCAP decoding or implementing a packet parser from scratch.
- eBPF or OS-specific kernel interfaces.
- Full intrusion prevention or automatic blocking.
- Neural-network training or deep learning.
- A production-grade threat-detection claim.
- A complex force-directed graph, elaborate animation or a large-scale graph engine.
- Distributed processing or cloud services.

Raw PCAP support using PcapPlusPlus, live capture, richer graph layouts and additional classifiers are future extensions only after the MVP works.

## 5. User experience

The initial application should have four clear areas:

1. **Summary area:** number of endpoints, flow records, protocols and flagged flows.
2. **Network topology:** IP endpoints as nodes; communication relationships as edges.
3. **Selection/details panel:** selected endpoint or connection details.
4. **Flow table:** individual records and their predicted labels.

Visual convention:

- Nodes represent IP endpoints, not guaranteed physical devices.
- Edges represent summarized communication between endpoints.
- Edge width may represent flow count or byte volume.
- A red edge means it contains one or more flows classified as ATTACK by the model; it does **not** mean the entire connection is confirmed malicious.
- Always make the number of underlying flows and the number flagged visible where practical.

## 6. Technology stack

| Area | Choice | Notes |
|---|---|---|
| Language | C++17 | Use a consistent standard and compiler settings. |
| Desktop GUI | Qt 6 Widgets | Cross-platform; choose a Qt kit compatible with each compiler. |
| Graph drawing | Qt Graphics View | `QGraphicsScene`, `QGraphicsView`, ellipse/line/text items. |
| Data structures | STL | `vector`, `unordered_set`, `map`/`unordered_map`, `array`, algorithms. |
| Input | CSV flow files | Use a small CSV parser or a carefully tested parser; do not naïvely split on commas if quoted fields may occur. |
| ML | Custom gradient boosting | Implement regression-tree training (split search), log-loss gradients, boosting rounds with a learning rate, and scoring in C++. No feature scaling needed. |
| Build | CMake | Verify from day one on Windows and Linux. |
| Dependencies | Qt installer / vcpkg where useful | Avoid introducing too many dependencies. |
| Tests | GoogleTest or focused executable tests | Test parser, aggregation, gradient boosting and evaluation separately. |
| Version control | Git + GitHub | Small commits, shared interfaces, code reviews. |

## 7. Development principle

Do not build networking, ML and graphics as disconnected demonstrations and combine them at the end. Agree on shared data structures and function contracts early. Every module must be independently testable, and the integrated application must work end-to-end by approximately Day 18–21.

See:
- [`docs/architecture.md`](docs/architecture.md) — component responsibilities, structures and data flow.
- [`docs/frontend.md`](docs/frontend.md) — the desktop app and website: what each screen does and how to build them.
- [`ml/README.md`](ml/README.md) — the XGBoost model, its data and its current limits.

## 8. Initial success criteria

By the end of the first 48 hours:

- Each team member can build the same small C++/CMake project.
- The selected Qt version and compiler work on each machine.
- The team has downloaded and inspected the actual CSV headers.
- The team knows whether the selected CSV contains Source IP and Destination IP.
- A simple C++ program reads a small sample file and prints selected rows.
- A basic Qt application draws a few hard-coded nodes and edges.
- The team has agreed on `FlowRecord` and `GraphData` interfaces.

**First coding task:** load a small CSV using C++ and print ten valid records. In parallel, make a Qt window draw a few hard-coded circles and connecting lines. Do not begin with gradient boosting, animation or live capture.
