cmake_minimum_required(VERSION 3.20)
project(FreeMagicLabSetup LANGUAGES CXX RC)

set(FREE_MAGIC_LAB_PAYLOAD "" CACHE PATH "Directory containing the lab application and signed driver")
if(NOT FREE_MAGIC_LAB_PAYLOAD)
    message(FATAL_ERROR "Set FREE_MAGIC_LAB_PAYLOAD to the lab bundle directory")
endif()
get_filename_component(lab_payload "${FREE_MAGIC_LAB_PAYLOAD}" ABSOLUTE)
set(lab_setup "${CMAKE_CURRENT_SOURCE_DIR}/../Setup.ps1")
set(lab_files
    "${lab_payload}/FreeMagic.exe"
    "${lab_payload}/Version.txt"
    "${lab_payload}/Driver/FreeMagicFilter.inf"
    "${lab_payload}/Driver/FreeMagicFilter.cat"
    "${lab_payload}/Driver/FreeMagicFilter.sys"
    "${lab_payload}/Driver/FreeMagic-Test.cer"
    "${lab_setup}"
    "${CMAKE_CURRENT_SOURCE_DIR}/../DriverMode.ps1"
)
foreach(file IN LISTS lab_files)
    if(NOT EXISTS "${file}")
        message(FATAL_ERROR "Missing lab installer input: ${file}")
    endif()
endforeach()

file(READ "${lab_payload}/Version.txt" lab_version)
string(STRIP "${lab_version}" lab_version)
if(NOT lab_version MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+\\.[0-9]+$")
    message(FATAL_ERROR "Version.txt must contain a four-part Windows version")
endif()
string(REPLACE "." "," lab_file_version "${lab_version}")
set(lab_manifest "${CMAKE_CURRENT_BINARY_DIR}/lab.manifest")
configure_file(lab.manifest.in "${lab_manifest}" @ONLY)
configure_file(bundle.rc.in bundle.rc @ONLY)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${lab_payload}/Version.txt")
set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/bundle.rc" PROPERTIES OBJECT_DEPENDS "${lab_files};${lab_manifest}")

add_executable(FreeMagicSetup WIN32 launcher.cpp ../../src/installer_signature.cpp "${CMAKE_CURRENT_BINARY_DIR}/bundle.rc")
target_compile_features(FreeMagicSetup PRIVATE cxx_std_20)
if(MSVC)
    target_compile_options(FreeMagicSetup PRIVATE /utf-8)
endif()
set_property(TARGET FreeMagicSetup PROPERTY MSVC_RUNTIME_LIBRARY MultiThreaded)
target_link_options(FreeMagicSetup PRIVATE /MANIFEST:NO)
target_link_libraries(FreeMagicSetup PRIVATE shell32 ole32 oleaut32 comctl32 advapi32 uuid wintrust crypt32 version)
