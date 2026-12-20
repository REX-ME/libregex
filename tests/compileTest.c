#include "testUtil.h"

#include <errno.h>
#include <stdlib.h>

// open*count + core + close*count
static int compileNested(const char* open, const char* core, const char* close, int count) {
    size_t openLen = strlen(open);
    size_t coreLen = strlen(core);
    size_t closeLen = strlen(close);
    size_t total = (size_t)count * (openLen + closeLen) + coreLen;
    char* buf = (char*)malloc(total + 1);
    if (!buf) {
        return -1;
    }
    char* p = buf;
    for (int i = 0; i < count; ++i) {
        memcpy(p, open, openLen);
        p += openLen;
    }
    memcpy(p, core, coreLen);
    p += coreLen;
    for (int i = 0; i < count; ++i) {
        memcpy(p, close, closeLen);
        p += closeLen;
    }
    *p = '\0';

    Regex* re = NULL;
    int rc = regexCompile(buf, total, 0, &re, NULL);
    regexFree(re);
    free(buf);
    return rc;
}

static void testErrorReport(void) {
    Regex* re = NULL;
    RegexError err = {0, 0, NULL};
    CHECK(regexCompile("(", 1, 0, &re, &err) == EINVAL);
    CHECK(re == NULL);
    CHECK(err.code == EINVAL && err.offset == 1 && err.message != NULL);
    CHECK(regexCompile("(", 1, 0, &re, NULL) == EINVAL);

    CHECK(regexCompile("a", 1, 0, &re, &err) == 0);
    CHECK(re != NULL && err.code == 0 && err.message == NULL);
    regexFree(re);
}

static void testArguments(void) {
    Regex* re = NULL;
    RegexError err = {0, 0, NULL};
    CHECK(regexCompile("a", 1, 0, NULL, &err) == EINVAL);
    CHECK(regexCompile(NULL, 3, 0, &re, &err) == EINVAL);
    CHECK(regexCompile("a", 1, 0x100, &re, &err) == EINVAL);
    CHECK(err.message != NULL);
    CHECK(regexCompile("a", 1, REGEX_ICASE | REGEX_MULTILINE | REGEX_DOTALL, &re, NULL) == 0);
    regexFree(re);

    CHECK(regexCompile("", 0, 0, &re, NULL) == 0);
    CHECK(regexMatch(re, "", 0, NULL, 0) == 1);
    regexFree(re);

    regexFree(NULL);
    CHECK(regexGroupCount(NULL) == 0);
    CHECK(regexGroupIndex(NULL, "a") == -1);
}

static void testGroupApi(void) {
    Regex* re = NULL;
    const char* pattern = "(a)(?:b)(?<n>c)";
    CHECK(regexCompile(pattern, strlen(pattern), 0, &re, NULL) == 0);
    CHECK(regexGroupCount(re) == 2);
    CHECK(regexGroupIndex(re, "n") == 2);
    CHECK(regexGroupIndex(re, "x") == -1);
    CHECK(regexGroupIndex(re, NULL) == -1);
    regexFree(re);
}

static void testLimits(void) {
    Regex* re = NULL;
    CHECK(regexCompile("a{1000}", 7, 0, &re, NULL) == 0);
    regexFree(re);
    CHECK(regexCompile("a{1001}", 7, 0, &re, NULL) == EINVAL);

    CHECK(compileNested("()", "", "", 255) == 0);
    CHECK(compileNested("()", "", "", 256) == EINVAL);

    CHECK(compileNested("(?:", "a", ")", 199) == 0);
    CHECK(compileNested("(?:", "a", ")", 200) == EINVAL);
}

static void testPosixLazy(void) {
    Regex* re = NULL;
    CHECK(regexCompile("a*?", 3, REGEX_POSIX, &re, NULL) == EINVAL);
    CHECK(regexCompile("a*?", 3, 0, &re, NULL) == 0);
    regexFree(re);
}

int main(void) {
    testErrorReport();
    testArguments();
    testGroupApi();
    testLimits();
    testPosixLazy();
    return TEST_RESULT();
}