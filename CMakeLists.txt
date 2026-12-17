cmake_minimum_required(VERSION 3.21)
project(HuffmanCompressor LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Core Svg)
qt_standard_project_setup()

# No .ui or .qrc files here, and the uic probe fails on this toolchain,
# so keep those two generators off. AUTOMOC stays on for Q_OBJECT.
set(CMAKE_AUTOUIC OFF)
set(CMAKE_AUTORCC OFF)

# Algorithm and file code only. Nothing here touches the screen.
add_library(huffcore STATIC
    src/Frequency.cpp
    src/FileUtils.cpp
    src/MinHeap.cpp
    src/HuffmanTree.cpp
    src/HuffmanHeader.cpp
    src/BitWriter.cpp
    src/BitReader.cpp
    src/Compressor.cpp)
target_include_directories(huffcore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

# Both directions live in src/Compressor.cpp. Phases 9 and 10 are the window
# and the testing pass.

# The window code is a static library so the smoke test can build and drive
# the real widgets instead of a copy of them.
qt_add_library(huffgui STATIC
    gui/AppSettings.h
    gui/MainWindow.cpp
    gui/MainWindow.h
    gui/Logo.cpp
    gui/Logo.h
    gui/Sidebar.cpp
    gui/Sidebar.h
    gui/Theme.cpp
    gui/Theme.h
    gui/pages/CharNames.h
    gui/pages/DashboardPage.cpp
    gui/pages/DashboardPage.h
    gui/pages/CompressPage.cpp
    gui/pages/CompressPage.h
    gui/pages/DecompressPage.cpp
    gui/pages/DecompressPage.h
    gui/pages/DropZone.h
    gui/pages/CodeExplorerPage.cpp
    gui/pages/CodeExplorerPage.h
    gui/pages/ArchiveInspectorPage.cpp
    gui/pages/ArchiveInspectorPage.h
    gui/pages/HistoryPage.cpp
    gui/pages/HistoryPage.h
    gui/pages/OutputNaming.h
    gui/pages/SettingsPage.cpp
    gui/pages/SettingsPage.h)
target_include_directories(huffgui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/gui)
# The sidebar's sample menu opens the same files the tests use.
target_compile_definitions(huffgui PUBLIC
    HUFF_SAMPLES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/samples")
target_link_libraries(huffgui PUBLIC huffcore Qt6::Widgets Qt6::Core Qt6::Svg)

# The only front end. There is no console target.
qt_add_executable(huffman-gui gui/main.cpp)
target_link_libraries(huffman-gui PRIVATE huffgui)

# Verification target. Not part of the application and not shipped: it checks
# the heap ordering rule and runs under ctest, or as a plain executable.
enable_testing()
add_executable(huffman-heap-test tests/MinHeapTest.cpp)
target_link_libraries(huffman-heap-test PRIVATE huffcore)
add_test(NAME heap_order COMMAND huffman-heap-test)
set_target_properties(huffman-heap-test PROPERTIES AUTOMOC OFF)   # no Qt types here

add_executable(huffman-tree-test tests/HuffmanTreeTest.cpp)
target_link_libraries(huffman-tree-test PRIVATE huffcore)
add_test(NAME tree_shape COMMAND huffman-tree-test)
set_target_properties(huffman-tree-test PROPERTIES AUTOMOC OFF)

add_executable(huffman-codes-test tests/GenerateCodesTest.cpp)
target_link_libraries(huffman-codes-test PRIVATE huffcore)
add_test(NAME codes_dfs COMMAND huffman-codes-test)
set_target_properties(huffman-codes-test PROPERTIES AUTOMOC OFF)

add_executable(huffman-header-test tests/HeaderTest.cpp)
target_link_libraries(huffman-header-test PRIVATE huffcore)
add_test(NAME header_format COMMAND huffman-header-test)
set_target_properties(huffman-header-test PROPERTIES AUTOMOC OFF)

add_executable(huffman-bits-test tests/BitTest.cpp)
target_link_libraries(huffman-bits-test PRIVATE huffcore)
add_test(NAME bits_packing COMMAND huffman-bits-test)
set_target_properties(huffman-bits-test PROPERTIES AUTOMOC OFF)

add_executable(huffman-compress-test tests/CompressTest.cpp)
target_link_libraries(huffman-compress-test PRIVATE huffcore)
target_compile_definitions(huffman-compress-test PRIVATE
    HUFF_SAMPLES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/samples")
add_test(NAME compress_file COMMAND huffman-compress-test)
set_target_properties(huffman-compress-test PROPERTIES AUTOMOC OFF)

add_executable(huffman-roundtrip-test tests/RoundTripTest.cpp)
target_link_libraries(huffman-roundtrip-test PRIVATE huffcore)
add_test(NAME randomised_roundtrip COMMAND huffman-roundtrip-test)
set_target_properties(huffman-roundtrip-test PROPERTIES AUTOMOC OFF)

add_executable(huffman-decompress-test tests/DecompressTest.cpp)
target_link_libraries(huffman-decompress-test PRIVATE huffcore)
target_compile_definitions(huffman-decompress-test PRIVATE
    HUFF_SAMPLES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/samples")
add_test(NAME decompress_roundtrip COMMAND huffman-decompress-test)
set_target_properties(huffman-decompress-test PROPERTIES AUTOMOC OFF)

# v2.0 Phase 1: the archive is untrusted input. Every header and payload check
# from the v1.x inspection is exercised here.
add_executable(huffman-validation-test tests/ValidationTest.cpp)
target_link_libraries(huffman-validation-test PRIVATE huffcore)
add_test(NAME archive_validation COMMAND huffman-validation-test)
set_target_properties(huffman-validation-test PROPERTIES AUTOMOC OFF)

# Drives the real window: presses the real buttons and reads the real labels.
add_executable(huffman-gui-test tests/GuiSmokeTest.cpp)
target_link_libraries(huffman-gui-test PRIVATE huffgui)
target_compile_definitions(huffman-gui-test PRIVATE
    HUFF_SAMPLES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/samples")
add_test(NAME gui_smoke COMMAND huffman-gui-test)
set_tests_properties(gui_smoke PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

# A GUI test loads Qt, so it needs MSYS2's bin first on PATH. Without this a
# second ucrt64/bin earlier on PATH (a bundled Git) supplies a different
# libstdc++-6.dll and the loader stops with 0xC0000139 before main() runs.
if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.22)
    set_tests_properties(gui_smoke PROPERTIES
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${CMAKE_PREFIX_PATH}/bin")
endif()
