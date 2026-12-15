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

# ---- Front end (Qt Widgets) -------------------------------------------
# Headers with Q_OBJECT are listed so AUTOMOC finds them in include/.
set(GUI_SOURCES
    src/main.cpp
    src/gui/MainWindow.cpp      include/gui/MainWindow.h
    src/gui/LoginDialog.cpp     include/gui/LoginDialog.h
    src/gui/Dashboard.cpp       include/gui/Dashboard.h
    src/gui/NetworkGraph.cpp    include/gui/NetworkGraph.h
    src/gui/NodeItem.cpp        include/gui/NodeItem.h
    src/gui/EdgeItem.cpp        include/gui/EdgeItem.h
    src/gui/DetailsPanel.cpp    include/gui/DetailsPanel.h
    src/gui/FlowTable.cpp       include/gui/FlowTable.h
    src/gui/DemoData.cpp        include/gui/DemoData.h
    src/gui/Logo.cpp            include/gui/Logo.h
    include/common/FlowRecord.h
    include/common/Prediction.h
    include/common/GraphData.h
    resources/resources.qrc
)

# ---- Data + ML modules -------------------------------------------------
# Add these when they have code (empty files are skipped for now):
#   src/data/CsvReader.cpp  src/data/DataValidator.cpp  src/data/FlowProcessor.cpp
#   src/ml/FeatureExtractor.cpp  src/ml/GradientBoosting.cpp  src/ml/ModelEvaluator.cpp
#   (src/ml/FeatureScaler.cpp is optional: tree models don't need scaled features)

# WIN32 = no console window on Windows (remove it to see std::cout while debugging)
add_executable(SecuroServ WIN32 ${GUI_SOURCES})
target_include_directories(SecuroServ PRIVATE include)
target_link_libraries(SecuroServ PRIVATE securoserv_auth Qt6::Widgets)

foreach(target SecuroServ securoserv_auth)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /utf-8)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra)
    endif()
endforeach()

# ---- ML tools (from the REHMAN branch) ---------------------------------
# Separate command-line programs, each with its own main(). Off by default so the
# desktop app builds without XGBoost installed. Turn on with:
#   cmake -S . -B build -DSECUROSERV_BUILD_ML_TOOLS=ON
# ml_train needs the XGBoost C library (Ubuntu: libxgboost-dev; Windows: vcpkg install xgboost).
option(SECUROSERV_BUILD_ML_TOOLS "Build the ml/ command-line tools" OFF)
if(SECUROSERV_BUILD_ML_TOOLS)
    add_executable(ml_csvparser ml/csvparser.cpp)
    add_executable(ml_csvaggregator ml/csvaggregator.cpp)
    target_include_directories(ml_csvparser PRIVATE ml)
    target_include_directories(ml_csvaggregator PRIVATE ml)
    # Look for the header and library directly (some packaged XGBoost CMake configs are broken).
    # If XGBoost is somewhere unusual, add -DCMAKE_PREFIX_PATH=<its install folder>.
    find_path(XGBOOST_INCLUDE_DIR xgboost/c_api.h)
    find_library(XGBOOST_LIBRARY NAMES xgboost)
    if(XGBOOST_INCLUDE_DIR AND XGBOOST_LIBRARY)
        add_executable(ml_train ml/model_loader.cpp)
        target_include_directories(ml_train PRIVATE ml ${XGBOOST_INCLUDE_DIR})
        target_link_libraries(ml_train PRIVATE ${XGBOOST_LIBRARY})
    else()
        message(WARNING "XGBoost not found: ml_train (ml/model_loader.cpp) will not be built")
    endif()
endif()

# ---- Tests -------------------------------------------------------------
# Run all with:  ctest --test-dir build --output-on-failure
if(SECUROSERV_BUILD_TESTS)
    enable_testing()
    add_executable(test_auth tests/auth/test_auth.cpp)
    target_link_libraries(test_auth PRIVATE securoserv_auth)
    add_test(NAME auth COMMAND test_auth)
endif()
