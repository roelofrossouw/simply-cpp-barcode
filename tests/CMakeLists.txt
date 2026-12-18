set(SC_TEST_LINK_LIBRARIES sc-barcode)

# Barcodes made with zxing-cpp's writer where it has one, else the same ones from tests/data.
add_sc_test(pdf417 LABELS unit TIMEOUT 120)
target_include_directories(test-pdf417 PRIVATE ${OpenCV_INCLUDE_DIRS})
target_link_libraries(test-pdf417 PRIVATE ${OpenCV_LIBS})
target_compile_definitions(test-pdf417 PRIVATE SC_BARCODE_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/data")

# QR codes made with sc-qrencode (a test dependency only); the other formats as for pdf417.
find_or_install_package(sc-qrencode simply-cpp-qrencode-dev simply-cpp-qrencode 5.0.0)
add_sc_test(reader LABELS unit TIMEOUT 120 LINK_LIBRARIES sc-barcode sc::sc-qrencode)
target_include_directories(test-reader PRIVATE ${OpenCV_INCLUDE_DIRS})
target_link_libraries(test-reader PRIVATE ${OpenCV_LIBS})
target_compile_definitions(test-reader PRIVATE SC_BARCODE_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/data")
