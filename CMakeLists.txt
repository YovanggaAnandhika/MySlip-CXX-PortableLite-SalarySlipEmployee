cmake_minimum_required(VERSION 3.20)

set(APP_CONFIG_FILE "${CMAKE_CURRENT_SOURCE_DIR}/app.config.json")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${APP_CONFIG_FILE}")
file(READ "${APP_CONFIG_FILE}" APP_CONFIG_JSON)

string(JSON APP_TARGET GET "${APP_CONFIG_JSON}" "appTarget")
string(JSON APP_NAME GET "${APP_CONFIG_JSON}" "appName")
string(JSON APP_SUBTITLE GET "${APP_CONFIG_JSON}" "appSubtitle")
string(JSON BRAND_UPPER GET "${APP_CONFIG_JSON}" "brandUpper")
string(JSON ORG_NAME GET "${APP_CONFIG_JSON}" "orgName")
string(JSON BUNDLE_ID GET "${APP_CONFIG_JSON}" "bundleId")
string(JSON CONTACT_EMAIL GET "${APP_CONFIG_JSON}" "contactEmail")
string(JSON APP_VERSION GET "${APP_CONFIG_JSON}" "version")

project(${APP_TARGET} VERSION ${APP_VERSION} LANGUAGES CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_program(CCACHE_PROGRAM ccache)
if(CCACHE_PROGRAM)
    set(CMAKE_CXX_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
endif()

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

if(APPLE)
    list(APPEND CMAKE_PREFIX_PATH
        "/opt/homebrew/opt/qt"
        "/opt/homebrew/opt/qt6"
        "/opt/homebrew/opt/openssl@3"
        "/opt/homebrew/opt/curl"
        "/usr/local/opt/qt"
    )
    set(ENV{PKG_CONFIG_PATH}
        "/opt/homebrew/opt/sqlcipher/lib/pkgconfig:/opt/homebrew/opt/qpdf/lib/pkgconfig:/opt/homebrew/opt/libzip/lib/pkgconfig:/opt/homebrew/opt/curl/lib/pkgconfig:/opt/homebrew/opt/openssl@3/lib/pkgconfig:$ENV{PKG_CONFIG_PATH}")
endif()

find_package(Qt6 REQUIRED COMPONENTS Widgets Network Gui Svg)
find_package(Qt6 COMPONENTS Test QUIET)
find_package(OpenSSL REQUIRED)
find_package(CURL REQUIRED)
find_package(PkgConfig REQUIRED)

pkg_check_modules(SQLCIPHER REQUIRED IMPORTED_TARGET sqlcipher)
pkg_check_modules(QPDF REQUIRED IMPORTED_TARGET libqpdf)
pkg_check_modules(LIBZIP REQUIRED IMPORTED_TARGET libzip)

file(GLOB_RECURSE PROJECT_HEADERS CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/include/*.h"
)
file(GLOB_RECURSE PROJECT_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)
list(REMOVE_ITEM PROJECT_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp")

set(FIRESTORE_SA_PATH "${CMAKE_CURRENT_SOURCE_DIR}/resources/config/firestore_sa.json")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${FIRESTORE_SA_PATH}")
if(EXISTS "${FIRESTORE_SA_PATH}")
    file(READ "${FIRESTORE_SA_PATH}" FIRESTORE_SA_RAW)
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/FirestoreEmbeddedSecret.h"
        "#pragma once\ninline constexpr const char* kFirestoreEmbeddedJson = R\"MYSLIP_SA(${FIRESTORE_SA_RAW})MYSLIP_SA\";\n")
else()
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/FirestoreEmbeddedSecret.h"
        "#pragma once\ninline constexpr const char* kFirestoreEmbeddedJson = \"\";\n")
endif()

add_library(salaryreport_core STATIC
    ${PROJECT_HEADERS}
    ${PROJECT_SOURCES}
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/salaryreport.qrc"
)

target_include_directories(salaryreport_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${CMAKE_CURRENT_BINARY_DIR}"
)

target_compile_definitions(salaryreport_core PUBLIC
    SQLITE_HAS_CODEC=1
    SALARYREPORT_PROJECT_ROOT="${CMAKE_CURRENT_SOURCE_DIR}"
    SALARYREPORT_APP_TARGET="${APP_TARGET}"
    SALARYREPORT_APP_NAME="${APP_NAME}"
    SALARYREPORT_APP_SUBTITLE="${APP_SUBTITLE}"
    SALARYREPORT_BRAND_UPPER="${BRAND_UPPER}"
    SALARYREPORT_ORG_NAME="${ORG_NAME}"
    SALARYREPORT_CONTACT_EMAIL="${CONTACT_EMAIL}"
    SALARYREPORT_APP_VERSION="${APP_VERSION}"
)

if(NOT CMAKE_BUILD_TYPE STREQUAL "Release")
    target_compile_definitions(salaryreport_core PUBLIC SALARYREPORT_DEV_BUILD)
endif()

target_link_libraries(salaryreport_core PUBLIC
    Qt6::Widgets
    Qt6::Network
    Qt6::Gui
    Qt6::Svg
    OpenSSL::Crypto
    CURL::libcurl
    PkgConfig::SQLCIPHER
    PkgConfig::QPDF
    PkgConfig::LIBZIP
)

target_precompile_headers(salaryreport_core PRIVATE
    <QDialog>
    <QHBoxLayout>
    <QLabel>
    <QLineEdit>
    <QObject>
    <QPushButton>
    <QString>
    <QTableWidget>
    <QVBoxLayout>
    <QWidget>
)

if(APPLE)
    set(MACOSX_ICON_FILE "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/app_logo.icns")
    set_source_files_properties("${MACOSX_ICON_FILE}" PROPERTIES MACOSX_PACKAGE_LOCATION "Resources")
    add_executable(${APP_TARGET} MACOSX_BUNDLE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp"
        "${MACOSX_ICON_FILE}"
    )
    set_target_properties(${APP_TARGET} PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_ICON_FILE "app_logo.icns"
        MACOSX_BUNDLE_GUI_IDENTIFIER "${BUNDLE_ID}"
        MACOSX_BUNDLE_BUNDLE_NAME "${APP_NAME}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${APP_VERSION}"
    )
else()
    add_executable(${APP_TARGET}
        "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp"
    )
endif()

target_link_libraries(${APP_TARGET} PRIVATE salaryreport_core)

if(Qt6Test_FOUND)
    enable_testing()
    add_executable(test_salaryreport
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_csv_pdf_db.cpp"
    )
    target_link_libraries(test_salaryreport PRIVATE salaryreport_core Qt6::Test)
    add_test(NAME SalaryReportTests COMMAND test_salaryreport)

    add_executable(e2e_module_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/e2e_module_test.cpp"
    )
    target_link_libraries(e2e_module_test PRIVATE salaryreport_core Qt6::Test)
    add_test(NAME E2EModuleTests COMMAND e2e_module_test)

    add_executable(e2e_crud_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/e2e_crud_test.cpp"
    )
    target_link_libraries(e2e_crud_test PRIVATE salaryreport_core Qt6::Test)
    add_test(NAME E2ECrudTests COMMAND e2e_crud_test)

    add_executable(e2e_ui_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/e2e_ui_test.cpp"
    )
    target_link_libraries(e2e_ui_test PRIVATE salaryreport_core Qt6::Test)
    add_test(NAME E2EUiTests COMMAND e2e_ui_test)

    add_executable(test_firestore_sync
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_firestore_sync.cpp"
    )
    target_link_libraries(test_firestore_sync PRIVATE salaryreport_core Qt6::Test)
    add_test(NAME FirestoreSyncTests COMMAND test_firestore_sync)
endif()
