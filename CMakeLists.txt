cmake_minimum_required(VERSION 3.20)
project(FreeMagic VERSION 0.1.0.28 LANGUAGES CXX RC)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(FREE_MAGIC_RELEASE_BASE "https://raw.githubusercontent.com/bgunn9in/free-magic/main/updates"
    CACHE STRING "HTTPS directory containing the three release manifests")
set(FREE_MAGIC_RELEASE_PAGE "https://github.com/bgunn9in/free-magic/releases"
    CACHE STRING "HTTPS release page for the browser update check")
set(FREE_MAGIC_UPDATE_PUBLISHER "" CACHE STRING "SHA-256 of the Authenticode installer signing certificate")
string(LENGTH "${FREE_MAGIC_UPDATE_PUBLISHER}" publisher_length)
if(NOT publisher_length EQUAL 0 AND
   (NOT publisher_length EQUAL 64 OR NOT FREE_MAGIC_UPDATE_PUBLISHER MATCHES "^[0-9A-Fa-f]+$"))
    message(FATAL_ERROR "FREE_MAGIC_UPDATE_PUBLISHER must be empty or a SHA-256 certificate thumbprint")
endif()
foreach(update_url IN ITEMS FREE_MAGIC_RELEASE_BASE FREE_MAGIC_RELEASE_PAGE)
    if(NOT "${${update_url}}" STREQUAL "" AND NOT "${${update_url}}" MATCHES "^https://[A-Za-z0-9:/_+%?.=&~-]+$")
        message(FATAL_ERROR "${update_url} must be an HTTPS URL")
    endif()
endforeach()

add_executable(free_magic_probe src/probe.cpp src/usb_probe.cpp src/usb_battery.cpp)
target_compile_features(free_magic_probe PRIVATE cxx_std_20)
target_compile_definitions(free_magic_probe PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(free_magic_probe PRIVATE cfgmgr32 hid setupapi user32)
if(MSVC)
    target_compile_options(free_magic_probe PRIVATE /W4)
endif()

add_library(free_magic_mapping src/key_mapping.cpp src/report_mapper.cpp)
target_compile_features(free_magic_mapping PUBLIC cxx_std_20)
target_include_directories(free_magic_mapping PUBLIC src)
if(MSVC)
    target_compile_options(free_magic_mapping PRIVATE /W4)
endif()

add_executable(free_magic_settings WIN32 src/settings_app.cpp src/settings_store.cpp src/filter_client.cpp src/windows_actions.cpp src/session_mapping.cpp
    src/settings_appearance.cpp src/settings_text.cpp src/settings_hints.cpp src/shortcut_dialog.cpp src/update_check.cpp src/update_install.cpp
    src/usb_battery.cpp src/installer_signature.cpp src/free_magic.rc)
target_compile_definitions(free_magic_settings PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX
    FREE_MAGIC_VERSION=L"${PROJECT_VERSION}" FREE_MAGIC_RELEASE_BASE=L"${FREE_MAGIC_RELEASE_BASE}"
    FREE_MAGIC_RELEASE_PAGE=L"${FREE_MAGIC_RELEASE_PAGE}" FREE_MAGIC_UPDATE_PUBLISHER=L"${FREE_MAGIC_UPDATE_PUBLISHER}")
target_link_libraries(free_magic_settings PRIVATE free_magic_mapping user32 gdi32 advapi32 cfgmgr32 shell32 powrprof dxva2
    ole32 oleaut32 wbemuuid comdlg32 comctl32 bthprops hid uuid wtsapi32 windowsapp dwmapi winhttp wintrust crypt32 version)
if(MSVC)
    target_compile_options(free_magic_settings PRIVATE /W4 /utf-8)
endif()

enable_testing()
add_test(NAME probe_path_matching COMMAND free_magic_probe --self-test)
add_executable(free_magic_mapping_test tests/key_mapping_test.cpp)
target_link_libraries(free_magic_mapping_test PRIVATE free_magic_mapping)
add_test(NAME keyboard_mapping COMMAND free_magic_mapping_test)
add_executable(free_magic_report_test tests/report_mapper_test.cpp)
target_link_libraries(free_magic_report_test PRIVATE free_magic_mapping)
add_test(NAME a1843_reports COMMAND free_magic_report_test)
add_executable(free_magic_bluetooth_writes_test tests/bluetooth_writes_test.cpp)
target_compile_features(free_magic_bluetooth_writes_test PRIVATE cxx_std_20)
add_test(NAME bluetooth_control_writes COMMAND free_magic_bluetooth_writes_test)
add_test(NAME settings_round_trip COMMAND free_magic_settings --self-test)
add_test(NAME localized_controls_fit COMMAND free_magic_settings --layout-audit "${CMAKE_CURRENT_BINARY_DIR}/localization-audit-$<CONFIG>.tsv")

option(FREE_MAGIC_QEMU_TESTS "Build the guest-side A1843 acceptance probe" OFF)
if(FREE_MAGIC_QEMU_TESTS)
    add_executable(free_magic_guest_test tests/qemu/guest.cpp src/filter_client.cpp src/usb_battery.cpp)
    target_compile_definitions(free_magic_guest_test PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_link_libraries(free_magic_guest_test PRIVATE free_magic_mapping cfgmgr32 hid user32)
endif()
