cmake_minimum_required(VERSION 3.31)
project(libRegex VERSION 1.0.0 LANGUAGES C)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(outDir "${CMAKE_CURRENT_SOURCE_DIR}/build")
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${outDir}")
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${outDir}")
    set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${outDir}")
    foreach(cfg DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
        set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${cfg} "${outDir}")
        set(CMAKE_LIBRARY_OUTPUT_DIRECTORY_${cfg} "${outDir}")
        set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY_${cfg} "${outDir}")
    endforeach()
endif()

find_package(RCM COMPONENTS Target CompilerOptions BuildConfig REQUIRED)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT WIN32)
    set(pic PIC)
endif()

rcmGetCompilerOptions(libRegexFlags OPTIONS WARN_STRICT ${PIC} UTF8 HIDE_SYMBOLS)

if(WIN32)
    rcmConfigureProfile(regexProf
        DEFINE WIN32_LEAN_AND_MEAN NOGDI NOUSER _CRT_SECURE_NO_WARNINGS
        OPTIONS ${libRegexFlags}
    )
else()
    rcmConfigureProfile(regexProf
        OPTIONS ${libRegexFlags}
    )
endif()

add_subdirectory(src)

option(_LIBREGEX_BUILD_TESTING "Build tests" OFF)
if(_LIBREGEX_BUILD_TESTING)
    enable_testing()
    add_subdirectory(tests)
endif()
