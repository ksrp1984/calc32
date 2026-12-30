cmake_minimum_required(VERSION 3.16)
project(calc32 VERSION 1.5.3 LANGUAGES C CXX)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_C_STANDARD 11)
option(SANITIZE "Memory and undefined behaviour checks" OFF)
option(BUILD_GUI "Build the program; OFF: only the engine and its tests, Qt is not needed" ON)
option(BUILD_TESTS "Build the tests" ON)
option(SYSTEM_CATCH2 "Take the test library Catch2 from the system, not from third_party" OFF)
if(WIN32)
    set(FRONTEND winapi CACHE STRING "The window: winapi or qt")
else()
    set(FRONTEND qt CACHE STRING "The window: qt; winapi is for Windows only")
endif()
if(BUILD_GUI AND FRONTEND STREQUAL "winapi")
    set(BUILD_WINAPI ON)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")     # one file that needs nothing else
elseif(BUILD_GUI)
    set(BUILD_QT ON)
endif()

if(MSVC)
    add_compile_options(/utf-8)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)    # it calls the standard functions "deprecated"
    set(NO_WARNINGS /W0)
else()
    set(NO_WARNINGS -w)
    set(WRAP -fwrapv)                                   # integers wrap around, as MSVC does by itself
endif()

if(BUILD_QT)
    # Not "NAMES Qt6 Qt5": with both installed, CMake takes the one that comes first in the directory.
    # -DQT_VERSION_MAJOR=5 asks for Qt 5
    if(NOT QT_VERSION_MAJOR EQUAL 5)
        find_package(Qt6 QUIET COMPONENTS Widgets)
    endif()
    if(Qt6_FOUND)
        set(QT_VERSION_MAJOR 6)
    else()
        find_package(Qt5 REQUIRED COMPONENTS Widgets)
        set(QT_VERSION_MAJOR 5)
        message(WARNING "Building with Qt 5. On Wayland its menus do not follow the mouse when the program is scaled. "
                        "Qt 6 is recommended (qt6-base-dev on Debian and Ubuntu).")
    endif()
    find_package(Qt${QT_VERSION_MAJOR} COMPONENTS Test)
    message(STATUS "Qt ${Qt${QT_VERSION_MAJOR}_VERSION}")
endif()

if(SANITIZE)
    add_compile_options(-g -fsanitize=address,undefined)
    add_link_options(-fsanitize=address,undefined)
endif()

# Exact arithmetic by Microsoft; the code is unmodified, so our warnings are off
file(GLOB RATPACK third_party/ratpack/Ratpack/*.cpp)
add_library(ratpack STATIC ${RATPACK})
target_include_directories(ratpack SYSTEM PUBLIC third_party/ratpack)
if(MSVC)
    target_compile_options(ratpack PRIVATE ${NO_WARNINGS} /FIcmath)
    target_compile_definitions(ratpack PUBLIC "_Frees_ptr_opt_=")   # an annotation missing from sal.h
else()
    target_compile_options(ratpack PRIVATE ${NO_WARNINGS} -include cmath ${WRAP})
endif()

# Button logic and engine: standard C and C++ only, the same on every system
set(CORE shared/core/calc_core.cpp shared/core/operations.cpp shared/core/conv_table.c)
add_library(calccore STATIC ${CORE} shared/engine/number.cpp shared/engine/rpn.cpp)
target_include_directories(calccore PUBLIC shared/core PRIVATE shared/engine)
target_link_libraries(calccore PRIVATE ratpack)

# Files that are a part of the program: each becomes a string in the table NAME, under its name without the extension
function(embed name)
    set(FILES)
    foreach(file ${ARGN})
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${file})
        get_filename_component(key ${file} NAME_WE)
        file(READ ${file} text)
        string(REPLACE "\\" "\\\\" text "${text}")
        string(REPLACE "\"" "\\\"" text "${text}")
        string(REPLACE "\n" "\\n\"\n\"" text "${text}")
        string(APPEND FILES "{ \"${key}\", \"${text}\" },\n")
    endforeach()
    configure_file(shared/embedded.cpp.in ${name}.cpp @ONLY)
endfunction()
file(GLOB LANGUAGE_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/shared/languages/*.txt)
file(GLOB THEME_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/shared/themes/*.qss)
embed(languageFiles ${LANGUAGE_FILES})

# Behaviour of the window, the same for every frontend; standard C++ only
add_library(calcapp STATIC shared/app/app.cpp shared/app/constants.cpp shared/app/language.cpp shared/app/layout.cpp
    shared/app/stylesheet.cpp shared/app/units.cpp ${CMAKE_CURRENT_BINARY_DIR}/languageFiles.cpp)
target_include_directories(calcapp PUBLIC shared/app)
target_compile_definitions(calcapp PUBLIC CALC_VERSION="${PROJECT_VERSION}")
target_link_libraries(calcapp PUBLIC calccore)
set_target_properties(calcapp calccore ratpack PROPERTIES C_EXTENSIONS OFF CXX_EXTENSIONS OFF)

# The Qt frontend
if(BUILD_QT)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(THEMES)
foreach(file ${THEME_FILES})
    get_filename_component(name ${file} NAME)
    string(APPEND THEMES "<file alias=\"${name}\">${file}</file>\n")
endforeach()
configure_file(frontends/qt/themes.qrc.in themes.qrc @ONLY)

add_library(calcui STATIC frontends/qt/mainwindow.cpp frontends/qt/mainwindow.h
    frontends/qt/system.cpp frontends/qt/system.h frontends/qt/theme.cpp frontends/qt/theme.h
    frontends/qt/history.cpp frontends/qt/history.h ${CMAKE_CURRENT_BINARY_DIR}/themes.qrc)
target_include_directories(calcui PUBLIC frontends/qt)
target_link_libraries(calcui PUBLIC calcapp Qt${QT_VERSION_MAJOR}::Widgets)

add_executable(calc32 frontends/qt/main.cpp res/res.qrc)
target_link_libraries(calc32 PRIVATE calcui)

include(GNUInstallDirs)
# Directories get mode 755 whatever the umask is; must come before the other install() calls
set(DIRS ${CMAKE_INSTALL_BINDIR} ${CMAKE_INSTALL_DATADIR}/applications ${CMAKE_INSTALL_DATADIR}/doc/calc32 ${CMAKE_INSTALL_MANDIR}/man1)
foreach(n scalable 16x16 22x22 24x24 32x32 48x48 64x64 128x128 256x256)
    list(APPEND DIRS ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${n}/apps)
endforeach()
install(CODE "set(INSTALL_DIRS \"${DIRS}\")\ninclude(\"${CMAKE_CURRENT_SOURCE_DIR}/install-dirs.cmake\")")
install(TARGETS calc32 DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES res/calc32.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES res/calc32.1 DESTINATION ${CMAKE_INSTALL_MANDIR}/man1)
install(FILES debian/copyright DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/calc32)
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
with 32-digit precision. Light, dark, classic and modern themes,
English, French and Russian interface.")
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_SECTION math)
set(CPACK_DEBIAN_PACKAGE_HOMEPAGE "https://github.com/ksrp1984/calc32")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)              # library dependencies are found automatically
if(QT_VERSION_MAJOR EQUAL 6)
    set(CPACK_DEBIAN_PACKAGE_RECOMMENDS qt6-wayland)
endif()
include(CPack)
set(CMAKE_AUTOMOC OFF)
set(CMAKE_AUTORCC OFF)
endif(BUILD_QT)

# The Windows frontend: calc32.exe, one file
if(BUILD_WINAPI)
enable_language(RC)
embed(themeFiles ${THEME_FILES})
add_library(calcwin STATIC frontends/winapi/draw.cpp frontends/winapi/history.cpp frontends/winapi/mainwindow.cpp frontends/winapi/system.cpp
    ${CMAKE_CURRENT_BINARY_DIR}/themeFiles.cpp)
target_include_directories(calcwin PUBLIC frontends/winapi)
target_compile_definitions(calcwin PUBLIC UNICODE _UNICODE _WIN32_WINNT=0x0A00)
target_link_libraries(calcwin PUBLIC calcapp gdiplus comctl32 dwmapi gdi32 user32)
if(MINGW)
    target_link_options(calcwin PUBLIC -static)
endif()
set(VERSION_PATCH ${PROJECT_VERSION_PATCH})
if(NOT VERSION_PATCH)
    set(VERSION_PATCH 0)
endif()
configure_file(frontends/winapi/calc32.rc.in calc32.rc @ONLY)
add_executable(calc32 WIN32 frontends/winapi/main.cpp ${CMAKE_CURRENT_BINARY_DIR}/calc32.rc)
target_link_libraries(calc32 PRIVATE calcwin)
if(MINGW)
    target_link_options(calc32 PRIVATE -municode)       # wWinMain
endif()
if(MSVC)
    target_link_options(calc32 PRIVATE /MANIFEST:NO)    # it is in calc32.rc
endif()
endif(BUILD_WINAPI)

# Tests: ctest --output-on-failure
if(NOT BUILD_TESTS)
    return()
endif()

# The same button logic with the original ReactOS engine (double)
set(REF tests/reactos-engine)
# conv_table.c as it was: the recording has its currencies and mistakes
add_library(calcref STATIC shared/core/calc_core.cpp shared/core/operations.cpp ${REF}/conv_table.c ${REF}/rpn_ieee.c ${REF}/fun_ieee.c ${REF}/utl_ieee.c ${REF}/compat/compat.c)
target_include_directories(calcref PUBLIC shared/core PRIVATE ${REF} ${REF}/compat)
include(CheckIncludeFile)
check_include_file(malloc.h HAVE_MALLOC_H)           # the original includes it; macOS does not have it
if(NOT HAVE_MALLOC_H)
    target_include_directories(calcref PRIVATE ${REF}/compat/no-malloc)
endif()
target_compile_definitions(calcref PRIVATE DISABLE_HTMLHELP_SUPPORT)
if(NOT MSVC)
    # without fused multiply-add, which ARM compilers use by default: the recording was made without it
    target_compile_options(calcref PRIVATE ${WRAP} -ffp-contract=off)
endif()
if(UNIX)
    target_link_libraries(calcref PUBLIC m)
endif()

add_executable(runner tests/runner.c)
target_link_libraries(runner PRIVATE calccore)
add_executable(runner-reactos tests/runner.c)
target_link_libraries(runner-reactos PRIVATE calcref)
set_target_properties(runner runner-reactos PROPERTIES LINKER_LANGUAGE CXX)

# Test library; speed does not matter here, so it is compiled without optimisation
if(SYSTEM_CATCH2)
    find_package(Catch2 3 REQUIRED)
    file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/catch2/catch_amalgamated.hpp "#include <catch2/catch_all.hpp>\n")
    add_library(catch2 INTERFACE)
    target_include_directories(catch2 INTERFACE ${CMAKE_CURRENT_BINARY_DIR}/catch2)
    target_link_libraries(catch2 INTERFACE Catch2::Catch2WithMain)
else()
    add_library(catch2 STATIC third_party/catch2/catch_amalgamated.cpp)
    target_include_directories(catch2 SYSTEM PUBLIC third_party/catch2)
    target_compile_options(catch2 PRIVATE ${NO_WARNINGS} $<IF:$<BOOL:${MSVC}>,/Od,-O0>)
endif()

enable_testing()
set(TEST_ENVIRONMENT
    "QT_QPA_PLATFORM=offscreen;LSAN_OPTIONS=suppressions=${CMAKE_CURRENT_SOURCE_DIR}/tests/lsan.supp:print_suppressions=0")
function(calc_test name)
    add_executable(${name} tests/${name}.cpp)
    target_include_directories(${name} PRIVATE shared/core)
    target_link_libraries(${name} PRIVATE ${ARGN})
    target_compile_definitions(${name} PRIVATE TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/tests"
        RUNNER="$<TARGET_FILE:runner>" RUNNER_REACTOS="$<TARGET_FILE:runner-reactos>")
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES ENVIRONMENT "${TEST_ENVIRONMENT}")
endfunction()

calc_test(test_core calccore catch2)
calc_test(test_input calccore catch2)
calc_test(test_logic calccore catch2)
calc_test(test_operations calccore catch2)
target_include_directories(test_operations PRIVATE shared/engine)
calc_test(test_units calcapp catch2)
calc_test(test_golden calcref catch2)
calc_test(test_app calcapp catch2)
calc_test(test_stylesheet calcapp catch2)
calc_test(test_xp calccore catch2)
calc_test(test_engines catch2)
add_dependencies(test_engines runner runner-reactos)
# independent check of all digits; skipped if libmpfr-dev is missing
find_library(MPFR_LIB mpfr)
find_library(GMP_LIB gmp)
find_path(MPFR_INC mpfr.h)
find_path(GMP_INC gmp.h)
if(MPFR_LIB AND GMP_LIB AND MPFR_INC AND GMP_INC)
    calc_test(test_precision calccore catch2 ${MPFR_LIB} ${GMP_LIB})
    target_include_directories(test_precision PRIVATE ${MPFR_INC} ${GMP_INC})
else()
    message(STATUS "libmpfr-dev not found: test_precision will not be built")
endif()

if(BUILD_WINAPI)
    # its own main(): GDI+ must be started; the manifest is needed for the same controls as in the program
    add_library(catch2_no_main STATIC third_party/catch2/catch_amalgamated.cpp)
    target_include_directories(catch2_no_main SYSTEM PUBLIC third_party/catch2)
    target_compile_options(catch2_no_main PRIVATE ${NO_WARNINGS} $<IF:$<BOOL:${MSVC}>,/Od,-O0>)
    target_compile_definitions(catch2_no_main PRIVATE CATCH_AMALGAMATED_CUSTOM_MAIN)
    calc_test(test_winapi calcwin catch2_no_main)
    target_sources(test_winapi PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/calc32.rc)
    if(MSVC)
        target_link_options(test_winapi PRIVATE /MANIFEST:NO)
    else()
        target_link_options(test_winapi PRIVATE -mconsole)
    endif()
endif()

if(BUILD_QT)
    add_test(NAME test_install COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_install.sh
        ${CMAKE_COMMAND} ${CMAKE_BINARY_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
    if(TARGET Qt${QT_VERSION_MAJOR}::Test)
        calc_test(test_ui calcui Qt${QT_VERSION_MAJOR}::Test)
        set_target_properties(test_ui PROPERTIES AUTOMOC ON)
        foreach(scale 1.1 1.5)                              # every size is rounded then
            add_test(NAME test_ui_${scale} COMMAND test_ui)
            set_tests_properties(test_ui_${scale} PROPERTIES ENVIRONMENT "${TEST_ENVIRONMENT};QT_SCALE_FACTOR=${scale}")
        endforeach()
    endif()
endif()
