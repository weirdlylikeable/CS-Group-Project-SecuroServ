cmake_minimum_required(VERSION 3.16)
project(SecuroServ VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Qt code generators: moc (signals/slots) and rcc (resources.qrc)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Network)

option(SECUROSERV_BUILD_TESTS "Build the unit tests" ON)

# ---- Login rules + local user store (no GUI, unit-tested) -------------
add_library(securoserv_auth STATIC
    src/auth/AuthRules.cpp      include/auth/AuthRules.h
    src/auth/UserStore.cpp      include/auth/UserStore.h
)
target_include_directories(securoserv_auth PUBLIC include)
# Qt6::Network provides QPasswordDigestor (PBKDF2)
target_link_libraries(securoserv_auth PUBLIC Qt6::Core Qt6::Network)

# ---- Shared data code (no GUI, unit-tested) ---------------------------
# Attack classes, flow filter and metrics used by the dashboard, graph and table.
add_library(securoserv_core STATIC
    src/common/FlowFilter.cpp   include/common/FlowFilter.h
    src/common/FlowCsv.cpp      include/common/FlowCsv.h
    src/common/TreeModel.cpp    include/common/TreeModel.h
    src/common/BatchPredictor.cpp include/common/BatchPredictor.h
    src/common/WebExport.cpp    include/common/WebExport.h
    include/common/AttackClasses.h
    include/common/FlowRecord.h
    include/common/Prediction.h
    include/common/GraphData.h
    include/common/ModelInfo.h
    include/common/Metrics.h
)
target_include_directories(securoserv_core PUBLIC include)
# The CSV reader and the model runner do the heavy work when a CSV is opened: optimise them even in
# a Debug build (GCC/Clang, e.g. Qt's MinGW), so opening a big file takes seconds, not tens of seconds.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(src/common/FlowCsv.cpp src/common/TreeModel.cpp src/common/BatchPredictor.cpp
                                PROPERTIES COMPILE_OPTIONS "-O2")
endif()
find_package(Threads REQUIRED)   # BatchPredictor predicts on several threads
target_link_libraries(securoserv_core PUBLIC Threads::Threads)

# ---- Front end (Qt Widgets) -------------------------------------------
# Headers with Q_OBJECT are listed so AUTOMOC finds them in include/.
set(GUI_SOURCES
    src/main.cpp
    src/gui/MainWindow.cpp      include/gui/MainWindow.h
    src/gui/LoginDialog.cpp     include/gui/LoginDialog.h
    src/gui/HeaderBar.cpp       include/gui/HeaderBar.h
    src/gui/DashboardPage.cpp   include/gui/DashboardPage.h
    src/gui/Charts.cpp          include/gui/Charts.h
    src/gui/NetworkGraph.cpp    include/gui/NetworkGraph.h
    src/gui/NodeItem.cpp        include/gui/NodeItem.h
    src/gui/EdgeItem.cpp        include/gui/EdgeItem.h
    src/gui/DetailsPanel.cpp    include/gui/DetailsPanel.h
    src/gui/FlowTable.cpp       include/gui/FlowTable.h
    src/gui/DemoData.cpp        include/gui/DemoData.h
    src/gui/ModelFile.cpp       include/gui/ModelFile.h
    src/gui/Logo.cpp            include/gui/Logo.h
    resources/resources.qrc
)

# ---- Data modules --------------------------------------------------------
# The CSV reader (common/FlowCsv) and the model runner (common/TreeModel, BatchPredictor,
# gui/ModelFile) are part of the app. The trained model ml/model_100_rounds.json is built into
# the app through resources/resources.qrc, so the app does not need XGBoost. XGBoost is only
# needed to train a new model: see the SECUROSERV_BUILD_ML_TOOLS option below.

# WIN32 = no console window on Windows (remove it to see std::cout while debugging)
add_executable(SecuroServ WIN32 ${GUI_SOURCES})
target_include_directories(SecuroServ PRIVATE include)
target_link_libraries(SecuroServ PRIVATE securoserv_auth securoserv_core Qt6::Widgets)

foreach(target SecuroServ securoserv_auth securoserv_core)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /utf-8)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra)
    endif()
endforeach()

# ---- Command-line tools (REHMAN and usman-ids branches) -----------------
# Separate programs, each with its own main(). Off by default so the desktop app
# builds without XGBoost installed. Turn on with:
#   cmake -S . -B build -DSECUROSERV_BUILD_ML_TOOLS=ON
# csv_check   src/Day1Folder/main.cpp       Day 1 CSV consistency check: csv_check [file.csv] (default data/monday.csv)
# datatype    src/Day2Folder/datatype.cpp   Day 2 value types per column: datatype [file.csv] (default data/monday.csv)
# clean_data  src/Day3Folder/CleanData.cpp  Day 3 makes train.csv-style files: clean_data in.csv out.csv
# ml_train    ml/model_loader.cpp  trains the six-class model (needs XGBoost: Ubuntu libxgboost-dev,
#             Windows vcpkg install xgboost). The desktop app itself does NOT need XGBoost.
# ml_test     ml/model_test.cpp    runs a saved model on a headerless 65-feature CSV
# The Day 1-3 data tools need nothing but a C++ compiler, so they are built with the app by
# default; the app's Tools menu runs them from the same build folder.
option(SECUROSERV_BUILD_DATA_TOOLS "Build csv_check, datatype and clean_data (run from the app's Tools menu)" ON)
if(SECUROSERV_BUILD_DATA_TOOLS)
    add_executable(csv_check src/Day1Folder/main.cpp)
    add_executable(datatype src/Day2Folder/datatype.cpp)
    add_executable(clean_data src/Day3Folder/CleanData.cpp)
endif()

option(SECUROSERV_BUILD_ML_TOOLS "Build ml_train and ml_test (need the XGBoost library)" OFF)
if(SECUROSERV_BUILD_ML_TOOLS)
    # Look for the header and library directly (some packaged XGBoost CMake configs are broken).
    # If XGBoost is somewhere unusual, add -DCMAKE_PREFIX_PATH=<its install folder>.
    find_path(XGBOOST_INCLUDE_DIR xgboost/c_api.h)
    find_library(XGBOOST_LIBRARY NAMES xgboost)
    if(XGBOOST_INCLUDE_DIR AND XGBOOST_LIBRARY)
        foreach(tool ml_train ml_test)
            if(tool STREQUAL "ml_train")
                add_executable(${tool} ml/model_loader.cpp)
            else()
                add_executable(${tool} ml/model_test.cpp)
            endif()
            target_include_directories(${tool} PRIVATE ${XGBOOST_INCLUDE_DIR})
            target_link_libraries(${tool} PRIVATE ${XGBOOST_LIBRARY})
        endforeach()
    else()
        message(WARNING "XGBoost not found: ml_train and ml_test will not be built")
    endif()
endif()

# ---- Tests -------------------------------------------------------------
# Run all with:  ctest --test-dir build --output-on-failure
if(SECUROSERV_BUILD_TESTS)
    enable_testing()
    add_executable(test_auth tests/auth/test_auth.cpp)
    target_link_libraries(test_auth PRIVATE securoserv_auth)
    add_test(NAME auth COMMAND test_auth)
    add_executable(test_flowfilter tests/common/test_flowfilter.cpp)
    target_link_libraries(test_flowfilter PRIVATE securoserv_core)
    add_test(NAME flowfilter COMMAND test_flowfilter)
    add_executable(test_metrics tests/common/test_metrics.cpp)
    target_link_libraries(test_metrics PRIVATE securoserv_core)
    add_test(NAME metrics COMMAND test_metrics)
    add_executable(test_treemodel tests/common/test_treemodel.cpp)
    target_link_libraries(test_treemodel PRIVATE securoserv_core)
    add_test(NAME treemodel COMMAND test_treemodel)
endif()
