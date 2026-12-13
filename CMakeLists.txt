cmake_minimum_required(VERSION 3.16)
project(SecuroServ VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Qt code generators: moc (signals/slots) and rcc (resources.qrc)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)

# ---- Front end (Qt Widgets) -------------------------------------------
# Headers with Q_OBJECT are listed so AUTOMOC finds them in include/.
set(GUI_SOURCES
    src/main.cpp
    src/gui/MainWindow.cpp      include/gui/MainWindow.h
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
#   src/ml/FeatureExtractor.cpp  src/ml/FeatureScaler.cpp
#   src/ml/KnnClassifier.cpp  src/ml/ModelEvaluator.cpp

# WIN32 = no console window on Windows (remove it to see std::cout while debugging)
add_executable(SecuroServ WIN32 ${GUI_SOURCES})
target_include_directories(SecuroServ PRIVATE include)
target_link_libraries(SecuroServ PRIVATE Qt6::Widgets)

if(MSVC)
    target_compile_options(SecuroServ PRIVATE /W4 /utf-8)
else()
    target_compile_options(SecuroServ PRIVATE -Wall -Wextra)
endif()
