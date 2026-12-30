cmake_minimum_required(VERSION 3.21)
project(ReqMaker VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets)

add_library(reqmaker_core STATIC
  src/core/Project.cpp src/core/Project.h
  src/core/Standard.cpp src/core/Standard.h
  src/core/Trace.cpp src/core/Trace.h
  src/core/ZipWriter.cpp src/core/ZipWriter.h
  src/core/XlsxExport.cpp src/core/XlsxExport.h
  src/core/DocxBuilder.cpp src/core/DocxBuilder.h
  src/core/SpecExport.cpp src/core/SpecExport.h
  src/core/ReportExport.cpp src/core/ReportExport.h)
target_include_directories(reqmaker_core PUBLIC src)
target_link_libraries(reqmaker_core PUBLIC Qt6::Core)
target_compile_definitions(reqmaker_core PUBLIC REQMAKER_VERSION="${PROJECT_VERSION}")

add_library(reqmaker_gui STATIC
  src/gui/Theme.cpp src/gui/Theme.h
  src/gui/Ribbon.cpp src/gui/Ribbon.h
  src/gui/StructurePage.cpp src/gui/StructurePage.h
  src/gui/Widgets.cpp src/gui/Widgets.h
  src/gui/Dialogs.cpp src/gui/Dialogs.h
  src/gui/RequirementsPage.cpp src/gui/RequirementsPage.h
  src/gui/TestsPage.cpp src/gui/TestsPage.h
  src/gui/VerificationPage.cpp src/gui/VerificationPage.h
  src/gui/TracePage.cpp src/gui/TracePage.h
  src/gui/DocumentPage.cpp src/gui/DocumentPage.h
  src/gui/MainWindow.cpp src/gui/MainWindow.h)
target_link_libraries(reqmaker_gui PUBLIC reqmaker_core Qt6::Gui Qt6::Widgets)

qt_add_executable(reqmaker WIN32 src/main.cpp)
target_link_libraries(reqmaker PRIVATE reqmaker_gui)
qt_add_resources(reqmaker icon PREFIX "/" BASE resources FILES resources/reqmaker.png)
if(WIN32)
  configure_file(resources/reqmaker.rc.in reqmaker.rc @ONLY)
  target_sources(reqmaker PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/reqmaker.rc")
elseif(APPLE)
  target_sources(reqmaker PRIVATE resources/reqmaker.icns LICENSE)
  set_source_files_properties(resources/reqmaker.icns LICENSE PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
  set_target_properties(reqmaker PROPERTIES OUTPUT_NAME ReqMaker MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_SOURCE_DIR}/resources/Info.plist.in")
endif()

# With a static Qt the result is one self-contained executable (see scripts/build-release.sh).
get_target_property(qt_type Qt6::Core TYPE)
if(qt_type STREQUAL "STATIC_LIBRARY")
  if(MINGW)
    add_link_options(-static)
    target_link_options(reqmaker PRIVATE -static -s)
  elseif(UNIX AND NOT APPLE)
    target_link_options(reqmaker PRIVATE -static-libgcc -static-libstdc++ -s)
  endif()
endif()

include(CTest)
if(BUILD_TESTING)
  find_package(Qt6 6.4 REQUIRED COMPONENTS Test)
  foreach(t core gui)
    qt_add_executable(tst_${t} tests/tst_${t}.cpp)
    target_link_libraries(tst_${t} PRIVATE reqmaker_gui Qt6::Test)
    target_compile_definitions(tst_${t} PRIVATE SAMPLE_FILE="${CMAKE_SOURCE_DIR}/examples/uav-sample.rmp")
    add_test(NAME ${t} COMMAND tst_${t})
    set_tests_properties(${t} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
  endforeach()
endif()
