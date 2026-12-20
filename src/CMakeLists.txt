set(regexSources regexParse.c regexCompile.c regexVm.c regexClass.c)

rcmConfigureObject(regexObj
    ALIAS regex::object
    SOURCES ${regexSources}
    PROFILE regexProf
    INCLUDE "${PROJECT_SOURCE_DIR}/include" "${CMAKE_CURRENT_SOURCE_DIR}"
    DEFINE _RCM_STATIC_
)

rcmAddLibrary(regexStatic
    STATIC
    DEFINE_LINKAGE
    ALIAS regex::static
    SOURCES $<TARGET_OBJECTS:regexObj>
    PUBLIC_INCLUDE "${PROJECT_SOURCE_DIR}/include"
)

rcmAddLibrary(regexShared
    SHARED
    DEFINE_LINKAGE
    ALIAS regex::lib
    SOURCES ${regexSources}
    PROFILE regexProf
    INCLUDE "${CMAKE_CURRENT_SOURCE_DIR}"
    PUBLIC_INCLUDE "${PROJECT_SOURCE_DIR}/include"
    DEFINE REGEX_EXPORTS
)

set_target_properties(regexShared PROPERTIES OUTPUT_NAME "regex" VERSION ${CMAKE_PROJECT_VERSION} SOVERSION ${CMAKE_PROJECT_VERSION_MAJOR})
if(WIN32)
    set_target_properties(regexStatic PROPERTIES OUTPUT_NAME "libregex")
else()
    set_target_properties(regexStatic PROPERTIES OUTPUT_NAME "regex")
endif()