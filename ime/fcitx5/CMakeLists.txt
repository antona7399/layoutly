cmake_minimum_required(VERSION 3.16)
project(layoutly-fcitx5 LANGUAGES CXX)

find_package(Fcitx5Core REQUIRED)
find_package(Fcitx5Utils REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(XKBCommon REQUIRED IMPORTED_TARGET xkbcommon)
include(GNUInstallDirs)

add_library(layoutly_core SHARED
    ../../core/corrector.cpp
    ../../core/layouts.cpp
    ../../core/spellcheck.cpp
    ../../core/settings.cpp
)
target_include_directories(layoutly_core PUBLIC ../../core)
target_compile_features(layoutly_core PUBLIC cxx_std_17)
target_link_libraries(layoutly_core PRIVATE PkgConfig::XKBCommon)
set_target_properties(layoutly_core PROPERTIES OUTPUT_NAME layoutly_core)

add_library(layoutly MODULE addon.cpp)
target_include_directories(layoutly PRIVATE ../../core)
target_compile_features(layoutly PRIVATE cxx_std_17)
target_link_libraries(layoutly PRIVATE Fcitx5::Core Fcitx5::Utils layoutly_core)
set_target_properties(layoutly PROPERTIES PREFIX "")

install(TARGETS layoutly_core LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}")
install(TARGETS layoutly LIBRARY DESTINATION "${FCITX_INSTALL_ADDONDIR}")
install(FILES layoutly-addon.conf DESTINATION "${FCITX_INSTALL_PKGDATADIR}/addon")
install(FILES layoutly.conf DESTINATION "${FCITX_INSTALL_PKGDATADIR}/inputmethod")
