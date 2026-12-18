cmake_minimum_required(VERSION 3.22)
set(SC_MODULE barcode)
project(simply-cpp-${SC_MODULE} HOMEPAGE_URL "https://github.com/roelofrossouw/simply-cpp-barcode" LANGUAGES CXX)
include(cmake/sc_bootstrap.cmake)

option(SC_BARCODE_BUILD_TESTS "Build simply-cpp-barcode tests" ${PROJECT_IS_TOP_LEVEL})

get_sc_version()
message(STATUS "SimplyCPP ${SC_MODULE} Version: ${SC_VERSION}")

# sc-core's rect and size (and sc::params for the examples); zxing-cpp (Apache-2.0) decodes every
# format, OpenCV enlarges, thresholds and reads pictures' files; both from the system and kept out
# of the headers.
find_or_install_package(sc-core simply-cpp-dev simply-cpp 4.0.0)
find_or_install_package(sc-geometry simply-cpp-geometry-dev simply-cpp-geometry 1.0.0)
find_or_install_package(ZXing libzxing-dev zxing-cpp)
find_or_install_package(OpenCV libopencv-dev opencv COMPONENTS core imgproc imgcodecs) # imgcodecs: reader::read(file or encoded)

set(SOURCE_OBJECTS)
set(SOURCE_LIBRARIES)
set(SOURCE_LINK_LIBRARIES)

add_sc_object(pdf417
        LINK_LIBRARIES sc::sc-core sc::sc-geometry ZXing::ZXing ${OpenCV_LIBS}
        PUBLIC_LINK_LIBRARIES sc::sc-core sc::sc-geometry ZXing::ZXing ${OpenCV_LIBS})
target_include_directories(sc-obj-pdf417 PRIVATE ${OpenCV_INCLUDE_DIRS})
add_sc_object(reader
        LINK_LIBRARIES sc::sc-core sc::sc-geometry ZXing::ZXing ${OpenCV_LIBS}
        PUBLIC_LINK_LIBRARIES sc::sc-core sc::sc-geometry ZXing::ZXing ${OpenCV_LIBS})
target_include_directories(sc-obj-reader PRIVATE ${OpenCV_INCLUDE_DIRS})

add_sc_libraries(DESCRIPTION "simply-cpp barcodes read from pictures: QR, Data Matrix, Aztec, PDF417 (poor scans too), linear codes (zxing-cpp, OpenCV)")
target_compile_features(sc-barcode PUBLIC cxx_std_20)
target_compile_features(sc-barcode-shared PUBLIC cxx_std_20)

install_sc_module(PATH_VARS CMAKE_INSTALL_INCLUDEDIR)
install(FILES cmake/SimplyCppFunctions.cmake cmake/sc_bootstrap.cmake
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/sc-barcode
        COMPONENT development)

if (SC_BARCODE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests sc-barcode-test)
endif ()

add_sc_example(sc-barcode-demo LINK_LIBRARIES sc::sc-core sc::sc-geometry sc::sc-barcode-shared ${OpenCV_LIBS})
add_sc_example(sc-barcode-read LINK_LIBRARIES sc::sc-core sc::sc-geometry sc::sc-barcode-shared)

# OpenCV's runtime package is named per release (406t64 on noble, 410 on resolute): the dev
# packages bring the right ones.
package_sc_module(DEV_DEPENDS "simply-cpp-dev (>= 4.0.0~)" "simply-cpp-geometry-dev (>= 1.0.0~)" libzxing-dev libopencv-dev)
