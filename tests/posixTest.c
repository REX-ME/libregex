#include "testUtil.h"

#include <errno.h>

static void testLongest(void) {
    RegexSpan sp[1];

    CHECK(rxSearch("a|ab", 0, "abc", sp, 1) == 1);
    CHECK_SPAN(sp[0], 0, 1);
    CHECK(rxSearch("a|ab", REGEX_POSIX, "abc", sp, 1) == 1);
    CHECK_SPAN(sp[0], 0, 2);

    CHECK(rxSearch("a|ab|abc", 0, "abcd", sp, 1) == 1);
    CHECK_SPAN(sp[0], 0, 1);
    CHECK(rxSearch("a|ab|abc", REGEX_POSIX, "abcd", sp, 1) == 1);
    CHECK_SPAN(sp[0], 0, 3);

    CHECK(rxSearch("|a", 0, "a", sp, 1) == 1);
    CHECK_SPAN(sp[0], 0, 0);
    CHECK(rxSearch("|a", REGEX_POSIX, "a", sp, 1) == 1);
    CHECK_SPAN(sp[0], 0, 1);
}

static void testLeftmost(void) {
    RegexSpan sp[1];
    // leftmost wins over a longer match further right
    CHECK(rxSearch("ab|bcde", REGEX_POSIX, "abcde", sp, 1) == 1);
    CHECK_SPAN(sp[0], 0, 2);
    CHECK(rxSearch("x*", REGEX_POSIX, "xxx", sp, 1) == 1);
    CHECK_SPAN(sp[0], 0, 3);
}

static void testSame(void) {
    RegexSpan sp[1];
    const unsigned modes[2] = {0, REGEX_POSIX};
    for (int i = 0; i < 2; ++i) {
        CHECK(rxSearch("(a|ab)(c|bcd)", modes[i], "abcd", sp, 1) == 1);
        CHECK_SPAN(sp[0], 0, 4);
        CHECK(rxSearch("(a*)*b", modes[i], "xaab", sp, 1) == 1);
        CHECK_SPAN(sp[0], 1, 4);
        CHECK(rxSearch("abc", modes[i], "xabcx", NULL, 0) == 1);
        CHECK(rxSearch("abc", modes[i], "xabx", NULL, 0) == 0);
    }
}

static void testFullAndNoSpans(void) {
    RegexSpan sp[1];
    CHECK(rxMatch("a|ab", REGEX_POSIX, "ab", sp, 1) == 1);
    CHECK_SPAN(sp[0], 0, 2);
    CHECK(rxSearch("a|ab", REGEX_POSIX, "ab", NULL, 0) == 1);
    CHECK(rxMatch("a|ab", REGEX_POSIX, "abc", NULL, 0) == 0);
}

static void testLazyRejected(void) {
    Regex* re = NULL;
    CHECK(regexCompile("a+?", 3, REGEX_POSIX, &re, NULL) == EINVAL);
    CHECK(re == NULL);
}

int main(void) {
    testLongest();
    testLeftmost();
    testSame();
    testFullAndNoSpans();
    testLazyRejected();
    return TEST_RESULT();
}