#include "testUtil.h"

#include <errno.h>

static void testLiteral(void) {
    RegexSpan sp[1];
    CHECK(rxSearch("abc", 0, "xxabcxx", sp, 1) == 1);
    CHECK_SPAN(sp[0], 2, 5);
    CHECK(rxSearch("abc", 0, "ab", NULL, 0) == 0);
    CHECK(rxSearch("", 0, "abc", sp, 1) == 1);
    CHECK_SPAN(sp[0], 0, 0);
}

static void testDot(void) {
    CHECK(rxSearch("a.c", 0, "abc", NULL, 0) == 1);
    CHECK(rxSearch("a.c", 0, "a\nc", NULL, 0) == 0);
    CHECK(rxSearch("a.c", REGEX_DOTALL, "a\nc", NULL, 0) == 1);
}

static void testClass(void) {
    RegexSpan sp[1];
    CHECK(rxSearch("[a-c]+", 0, "xxabcabx", sp, 1) == 1);
    CHECK_SPAN(sp[0], 2, 7);
    CHECK(rxSearch("[^a-c]", 0, "abcd", sp, 1) == 1);
    CHECK_SPAN(sp[0], 3, 4);
    CHECK(rxSearch("\\d+", 0, "ab123cd", sp, 1) == 1);
    CHECK_SPAN(sp[0], 2, 5);
    CHECK(rxSearch("\\w+", 0, "  foo_1 ", sp, 1) == 1);
    CHECK_SPAN(sp[0], 2, 7);
    CHECK(rxSearch("\\s", 0, "ab c", sp, 1) == 1);
    CHECK_SPAN(sp[0], 2, 3);
    CHECK(rxSearch("\\D", 0, "12a", sp, 1) == 1);
    CHECK_SPAN(sp[0], 2, 3);
    CHECK(rxSearch("[]a]+", 0, "x]a]", sp, 1) == 1);
    CHECK_SPAN(sp[0], 1, 4);
    CHECK(rxSearch("[\\d.]+", 0, "v1.25x", sp, 1) == 1);
    CHECK_SPAN(sp[0], 1, 5);
    CHECK(rxSearch("[a-]+", 0, "x-a-", sp, 1) == 1);
    CHECK_SPAN(sp[0], 1, 4);
}

static void testQuantifier(void) {
    RegexSpan sp[1];
    CHECK(rxSearch("a{2,3}", 0, "aaaa", sp, 1) == 1);
    CHECK_SPAN(sp[0], 0, 3);
    CHECK(rxSearch("a{2}", 0, "aaaa", sp, 1) == 1);
    CHECK_SPAN(sp[0], 0, 2);
    CHECK(rxSearch("a{2,}", 0, "aaaa", sp, 1) == 1);
    CHECK_SPAN(sp[0], 0, 4);
    CHECK(rxSearch("ab?c", 0, "ac", NULL, 0) == 1);
    CHECK(rxSearch("ab?c", 0, "abc", NULL, 0) == 1);
    CHECK(rxSearch("ab?c", 0, "abbc", NULL, 0) == 0);
    CHECK(rxSearch("a*", 0, "baaa", sp, 1) == 1);
    CHECK_SPAN(sp[0], 0, 0);
    CHECK(rxSearch("a+", 0, "baaa", sp, 1) == 1);
    CHECK_SPAN(sp[0], 1, 4);
    CHECK(rxSearch("ba{0}c", 0, "bc", NULL, 0) == 1);
    // braces that are not a quantifier are literals
    CHECK(rxSearch("a{,3}", 0, "a{,3}", sp, 1) == 1);
    CHECK_SPAN(sp[0], 0, 5);
    CHECK(rxSearch("a{2", 0, "a{2", NULL, 0) == 1);
}

static void testLazy(void) {
    RegexSpan sp[1];
    CHECK(rxSearch("a+?", 0, "aaa", sp, 1) == 1);
    CHECK_SPAN(sp[0], 0, 1);
    CHECK(rxSearch("a*?b", 0, "aaab", sp, 1) == 1);
    CHECK_SPAN(sp[0], 0, 4);
    CHECK(rxSearch("<.+?>", 0, "<a><b>", sp, 1) == 1);
    CHECK_SPAN(sp[0], 0, 3);
    CHECK(rxSearch("<.+>", 0, "<a><b>", sp, 1) == 1);
    CHECK_SPAN(sp[0], 0, 6);
    CHECK(rxSearch("a{2,3}?", 0, "aaaa", sp, 1) == 1);
    CHECK_SPAN(sp[0], 0, 2);
    CHECK(rxSearch("a??", 0, "a", sp, 1) == 1);
    CHECK_SPAN(sp[0], 0, 0);
}

static void testGroups(void) {
    RegexSpan sp[3];
    CHECK(rxSearch("(a)(b)?", 0, "ac", sp, 3) == 1);
    CHECK_SPAN(sp[0], 0, 1);
    CHECK_SPAN(sp[1], 0, 1);
    CHECK_SPAN(sp[2], NO_SPAN, NO_SPAN);

    CHECK(rxSearch("(a)(b)?", 0, "abx", sp, 3) == 1);
    CHECK_SPAN(sp[0], 0, 2);
    CHECK_SPAN(sp[1], 0, 1);
    CHECK_SPAN(sp[2], 1, 2);

    CHECK(rxSearch("(a)|(b)", 0, "b", sp, 3) == 1);
    CHECK_SPAN(sp[0], 0, 1);
    CHECK_SPAN(sp[1], NO_SPAN, NO_SPAN);
    CHECK_SPAN(sp[2], 0, 1);

    // last iteration wins
    CHECK(rxSearch("(a|b)*", 0, "ab", sp, 2) == 1);
    CHECK_SPAN(sp[0], 0, 2);
    CHECK_SPAN(sp[1], 1, 2);

    CHECK(rxSearch("(?:ab)+", 0, "ababab", sp, 1) == 1);
    CHECK_SPAN(sp[0], 0, 6);

    // more spans than groups
    CHECK(rxSearch("(a)", 0, "a", sp, 3) == 1);
    CHECK_SPAN(sp[1], 0, 1);
    CHECK_SPAN(sp[2], NO_SPAN, NO_SPAN);

    // fewer spans than groups
    CHECK(rxSearch("(a)(b)", 0, "ab", sp, 1) == 1);
    CHECK_SPAN(sp[0], 0, 2);

    // empty loop body terminates
    CHECK(rxSearch("(a*)*", 0, "b", sp, 1) == 1);
    CHECK_SPAN(sp[0], 0, 0);
}

static void testNamedGroups(void) {
    Regex* re = NULL;
    RegexSpan sp[3];
    const char* pattern = "(?<year>\\d{4})-(?P<mon>\\d{2})";
    const char* text = "on 2026-12-20";
    CHECK(regexCompile(pattern, strlen(pattern), 0, &re, NULL) == 0);
    CHECK(regexGroupCount(re) == 2);
    CHECK(regexGroupIndex(re, "year") == 1);
    CHECK(regexGroupIndex(re, "mon") == 2);
    CHECK(regexGroupIndex(re, "x") == -1);
    CHECK(regexSearch(re, text, strlen(text), 0, sp, 3) == 1);
    CHECK_SPAN(sp[0], 3, 10);
    CHECK_SPAN(sp[1], 3, 7);
    CHECK_SPAN(sp[2], 8, 10);
    regexFree(re);
}

static void testAnchors(void) {
    RegexSpan sp[1];
    CHECK(rxSearch("^abc", 0, "abc", NULL, 0) == 1);
    CHECK(rxSearch("^abc", 0, "xabc", NULL, 0) == 0);
    CHECK(rxSearch("abc$", 0, "abc", NULL, 0) == 1);
    CHECK(rxSearch("abc$", 0, "abcx", NULL, 0) == 0);
    CHECK(rxSearch("abc$", 0, "abc\n", NULL, 0) == 0);
    CHECK(rxSearch("\\Aabc\\z", 0, "abc", NULL, 0) == 1);
    CHECK(rxSearch("\\Aa", 0, "ba", NULL, 0) == 0);

    CHECK(rxSearch("^b", 0, "a\nb", NULL, 0) == 0);
    CHECK(rxSearch("^b", REGEX_MULTILINE, "a\nb", sp, 1) == 1);
    CHECK_SPAN(sp[0], 2, 3);
    CHECK(rxSearch("a$", REGEX_MULTILINE, "a\nb", NULL, 0) == 1);
    CHECK(rxSearch("\\Ab", REGEX_MULTILINE, "a\nb", NULL, 0) == 0);
}

static void testWordBoundary(void) {
    RegexSpan sp[1];
    CHECK(rxSearch("\\bfoo\\b", 0, "a foo b", sp, 1) == 1);
    CHECK_SPAN(sp[0], 2, 5);
    CHECK(rxSearch("\\bfoo\\b", 0, "afoob", NULL, 0) == 0);
    CHECK(rxSearch("\\bfoo", 0, "xfoo", NULL, 0) == 0);
    CHECK(rxSearch("\\Boo", 0, "foo", sp, 1) == 1);
    CHECK_SPAN(sp[0], 1, 3);
    CHECK(rxSearch("\\b", 0, "", NULL, 0) == 0);
    CHECK(rxSearch("\\B", 0, "", NULL, 0) == 1);
}

static void testOffset(void) {
    Regex* re = NULL;
    RegexSpan sp[1];
    const char* text = "foo foo";

    CHECK(regexCompile("\\bfoo", 5, 0, &re, NULL) == 0);
    CHECK(regexSearch(re, text, 7, 0, sp, 1) == 1);
    CHECK_SPAN(sp[0], 0, 3);
    CHECK(regexSearch(re, text, 7, 1, sp, 1) == 1);
    CHECK_SPAN(sp[0], 4, 7);
    CHECK(regexSearch(re, text, 7, 5, sp, 1) == 0);
    regexFree(re);

    // anchors are absolute, not relative to the offset
    CHECK(regexCompile("^a", 2, 0, &re, NULL) == 0);
    CHECK(regexSearch(re, "aa", 2, 1, NULL, 0) == 0);
    regexFree(re);

    CHECK(regexCompile("a*", 2, 0, &re, NULL) == 0);
    CHECK(regexSearch(re, "aa", 2, 2, sp, 1) == 1);
    CHECK_SPAN(sp[0], 2, 2);
    CHECK(regexSearch(re, "aa", 2, 3, sp, 1) == 0);
    regexFree(re);
}

static void testIcase(void) {
    RegexSpan sp[1];
    CHECK(rxSearch("abc", REGEX_ICASE, "xABC", sp, 1) == 1);
    CHECK_SPAN(sp[0], 1, 4);
    CHECK(rxSearch("[a-c]+", REGEX_ICASE, "AbC", sp, 1) == 1);
    CHECK_SPAN(sp[0], 0, 3);
    CHECK(rxSearch("\\x41", REGEX_ICASE, "a", NULL, 0) == 1);
    CHECK(rxSearch("[^a]", REGEX_ICASE, "A", NULL, 0) == 0);
    CHECK(rxSearch("abc", 0, "ABC", NULL, 0) == 0);
}

static void testFullMatch(void) {
    RegexSpan sp[1];
    CHECK(rxMatch("a|ab", 0, "ab", sp, 1) == 1);
    CHECK_SPAN(sp[0], 0, 2);
    CHECK(rxMatch("a", 0, "ab", NULL, 0) == 0);
    CHECK(rxMatch("b", 0, "ab", NULL, 0) == 0);
    CHECK(rxMatch("", 0, "", NULL, 0) == 1);
    CHECK(rxMatch("a*", 0, "aaa", sp, 1) == 1);
    CHECK_SPAN(sp[0], 0, 3);
}

static void testNulBytes(void) {
    Regex* re = NULL;
    CHECK(regexCompile("a\0b", 3, 0, &re, NULL) == 0);
    CHECK(regexMatch(re, "a\0b", 3, NULL, 0) == 1);
    CHECK(regexMatch(re, "a\0c", 3, NULL, 0) == 0);
    regexFree(re);

    CHECK(regexCompile("a.b", 3, 0, &re, NULL) == 0);
    CHECK(regexMatch(re, "a\0b", 3, NULL, 0) == 1);
    regexFree(re);
}

static void testInvalidArguments(void) {
    Regex* re = NULL;
    CHECK(regexCompile("a", 1, 0, &re, NULL) == 0);
    CHECK(regexSearch(NULL, "a", 1, 0, NULL, 0) == -EINVAL);
    CHECK(regexMatch(NULL, "a", 1, NULL, 0) == -EINVAL);
    CHECK(regexSearch(re, NULL, 1, 0, NULL, 0) == -EINVAL);
    CHECK(regexMatch(re, NULL, 1, NULL, 0) == -EINVAL);
    regexFree(re);
}

int main(void) {
    testLiteral();
    testDot();
    testClass();
    testQuantifier();
    testLazy();
    testGroups();
    testNamedGroups();
    testAnchors();
    testWordBoundary();
    testOffset();
    testIcase();
    testFullMatch();
    testNulBytes();
    testInvalidArguments();
    return TEST_RESULT();
}