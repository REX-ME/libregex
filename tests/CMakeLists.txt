rcmAddTest(regexClassTest
    SOURCES classTest.c
    PROFILE regexProf
    INCLUDE "${CMAKE_CURRENT_SOURCE_DIR}"
    LINK regex::object
    LABELS unit
)

rcmAddTest(regexParseTest
    SOURCES parseTest.c
    INCLUDE "${CMAKE_CURRENT_SOURCE_DIR}"
    LINK regex::object
    LABELS unit
)

foreach(name compile match posix stress)
    rcmAddTest(regex_${name}Test
        SOURCES ${name}Test.c
        PROFILE regexProf
        INCLUDE "${CMAKE_CURRENT_SOURCE_DIR}"
        LINK regex::lib
        LABELS api
    )
endforeach()

rcmAddTest(regexStaticTest
    SOURCES staticTest.c
    INCLUDE "${CMAKE_CURRENT_SOURCE_DIR}"
    LINK regex::static
    LABELS api
)