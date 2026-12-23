cmake_minimum_required(VERSION 3.16)
project(calc32 VERSION 1.0.1 LANGUAGES C CXX)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_C_STANDARD 11)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
option(SANITIZE "Memory and undefined behaviour checks" OFF)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets)
find_package(Qt${QT_VERSION_MAJOR} COMPONENTS Test)
message(STATUS "Qt ${QT_VERSION}")

if(SANITIZE)
    add_compile_options(-g -fsanitize=address,undefined)
    add_link_options(-fsanitize=address,undefined)
endif()

# Exact arithmetic by Microsoft; the code is unmodified, so our warnings are off
file(GLOB RATPACK third_party/ratpack/Ratpack/*.cpp)
add_library(ratpack STATIC ${RATPACK})
target_include_directories(ratpack SYSTEM PUBLIC third_party/ratpack)
target_compile_options(ratpack PRIVATE -w -include cmath -fwrapv)

# Button logic and engine, no Qt
set(CORE core/calc_core.cpp core/conv_table.c compat/compat.c)
add_library(calccore STATIC ${CORE} engine/number.cpp engine/rpn.cpp)
target_include_directories(calccore PUBLIC core compat PRIVATE engine)
target_link_libraries(calccore PUBLIC ratpack m)

# Window
add_library(calcui STATIC ui/mainwindow.cpp ui/mainwindow.h ui/theme.cpp ui/theme.h)
target_include_directories(calcui PUBLIC ui)
target_compile_definitions(calcui PRIVATE CALC_VERSION="${PROJECT_VERSION}")
target_link_libraries(calcui PUBLIC calccore Qt${QT_VERSION_MAJOR}::Widgets)

add_executable(calc32 ui/main.cpp res/res.qrc)
target_link_libraries(calc32 PRIVATE calcui)

include(GNUInstallDirs)
# Directories get mode 755 whatever the umask is; must come before the other install() calls
set(DIRS ${CMAKE_INSTALL_BINDIR} ${CMAKE_INSTALL_DATADIR}/applications ${CMAKE_INSTALL_DATADIR}/doc/calc32)
foreach(n scalable 16x16 22x22 24x24 32x32 48x48 64x64 128x128 256x256)
    list(APPEND DIRS ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${n}/apps)
endforeach()
install(CODE "set(INSTALL_DIRS \"${DIRS}\")\ninclude(\"${CMAKE_CURRENT_SOURCE_DIR}/install-dirs.cmake\")")
install(TARGETS calc32 DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES res/calc32.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES packaging/copyright DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/calc32)
set(ICONS ${CMAKE_INSTALL_DATADIR}/icons/hicolor)
install(FILES res/calc32.svg DESTINATION ${ICONS}/scalable/apps)
foreach(n 16 22 24 32 48 64 128 256)
    install(FILES res/icon-${n}.png DESTINATION ${ICONS}/${n}x${n}/apps RENAME calc32.png)
endforeach()
add_custom_target(uninstall COMMAND ${CMAKE_COMMAND}
    -DMANIFEST=${CMAKE_BINARY_DIR}/install_manifest.txt -P ${CMAKE_SOURCE_DIR}/uninstall.cmake)

# Debian package: cpack --config build/CPackConfig.cmake
set(CPACK_GENERATOR DEB)
set(CPACK_PACKAGING_INSTALL_PREFIX /usr)
set(CPACK_STRIP_FILES ON)
set(CPACK_PRE_BUILD_SCRIPTS "${CMAKE_CURRENT_SOURCE_DIR}/packaging/fix-permissions.cmake")
set(CPACK_PACKAGE_CONTACT "ksrp1984 <73793780+ksrp1984@users.noreply.github.com>")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "classic Windows XP-style calculator")
set(CPACK_DEBIAN_PACKAGE_DESCRIPTION "Standard and scientific modes, Hex/Oct/Bin, statistics and unit conversion
with 32-digit precision. Light, dark and classic themes,
English and Russian interface.")
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_SECTION math)
set(CPACK_DEBIAN_PACKAGE_HOMEPAGE "https://github.com/ksrp1984/calc32")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)              # library dependencies are found automatically
if(QT_VERSION_MAJOR EQUAL 6)
    set(CPACK_DEBIAN_PACKAGE_RECOMMENDS qt6-wayland)
endif()
include(CPack)

# Tests: ctest --output-on-failure
option(BUILD_TESTS "Build the tests" ON)
if(NOT BUILD_TESTS)
    return()
endif()

# The same button logic with the original ReactOS engine (double)
set(REF tests/reactos-engine)
add_library(calcref STATIC ${CORE} ${REF}/rpn_ieee.c ${REF}/fun_ieee.c ${REF}/utl_ieee.c)
target_include_directories(calcref PUBLIC core compat PRIVATE ${REF})
target_compile_definitions(calcref PRIVATE DISABLE_HTMLHELP_SUPPORT)
target_compile_options(calcref PRIVATE -fwrapv)      # integers wrap around, as on Windows
target_link_libraries(calcref PUBLIC m)

add_executable(runner tests/runner.c)
target_link_libraries(runner PRIVATE calccore)
add_executable(runner-reactos tests/runner.c)
target_link_libraries(runner-reactos PRIVATE calcref)
set_target_properties(runner runner-reactos PROPERTIES LINKER_LANGUAGE CXX)

if(TARGET Qt${QT_VERSION_MAJOR}::Test)
    enable_testing()
    function(calc_test name)
        add_executable(${name} tests/${name}.cpp)
        target_link_libraries(${name} PRIVATE ${ARGN} Qt${QT_VERSION_MAJOR}::Test)
        target_compile_definitions(${name} PRIVATE TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/tests"
            RUNNER="$<TARGET_FILE:runner>" RUNNER_REACTOS="$<TARGET_FILE:runner-reactos>")
        add_test(NAME ${name} COMMAND ${name})
        set_tests_properties(${name} PROPERTIES ENVIRONMENT
            "QT_QPA_PLATFORM=offscreen;LSAN_OPTIONS=suppressions=${CMAKE_CURRENT_SOURCE_DIR}/tests/lsan.supp:print_suppressions=0")
    endfunction()
    calc_test(test_core calccore)
    calc_test(test_golden calcref)
    calc_test(test_xp calccore)
    calc_test(test_engines)
    calc_test(test_ui calcui)
    add_test(NAME test_install COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_install.sh
        ${CMAKE_COMMAND} ${CMAKE_BINARY_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
    # independent check of all digits; skipped if libmpfr-dev is missing
    find_library(MPFR_LIB mpfr)
    find_library(GMP_LIB gmp)
    find_path(MPFR_INC mpfr.h)
    if(MPFR_LIB AND GMP_LIB AND MPFR_INC)
        calc_test(test_precision calccore ${MPFR_LIB} ${GMP_LIB})
    else()
        message(STATUS "libmpfr-dev not found: test_precision will not be built")
    endif()
endif()
