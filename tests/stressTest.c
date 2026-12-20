#include "testUtil.h"

#include <errno.h>
#include <stdlib.h>

// count times `fill`, then `last`
static char* makeText(size_t count, char fill, char last) {
    char* text = (char*)malloc(count + 2);
    if (!text) {
        return NULL;
    }
    memset(text, fill, count);
    text[count] = last;
    text[count + 1] = '\0';
    return text;
}

static void testBacktrackingBombs(void) {
    char* a = makeText(100000, 'a', 'b');
    char* x = makeText(100000, 'x', 'z');
    CHECK(a != NULL && x != NULL);
    if (a && x) {
        CHECK(rxSearch("(a+)+$", 0, a, NULL, 0) == 0);
        CHECK(rxSearch("(a|aa)+$", 0, a, NULL, 0) == 0);
        CHECK(rxSearch("(a*)*c", 0, a, NULL, 0) == 0);
        CHECK(rxSearch("(x+x+)+y", 0, x, NULL, 0) == 0);
        CHECK(rxSearch("(a+)+$", REGEX_POSIX, a, NULL, 0) == 0);
    }
    free(a);
    free(x);
}

static void testLongText(void) {
    char* text = makeText(1000000, 'a', 'c');
    CHECK(text != NULL);
    if (text) {
        CHECK(rxSearch("a*b", 0, text, NULL, 0) == 0);
        CHECK(rxSearch("c$", 0, text, NULL, 0) == 1);
    }
    free(text);
}

static void testLongSpans(void) {
    RegexSpan sp[2];
    char* text = makeText(100000, 'a', 'b');
    CHECK(text != NULL);
    if (text) {
        CHECK(rxSearch("(a*)b", 0, text, sp, 2) == 1);
        CHECK_SPAN(sp[0], 0, 100001);
        CHECK_SPAN(sp[1], 0, 100000);
    }
    free(text);
}

static void testBigRepeat(void) {
    RegexSpan sp[1];
    char* text = makeText(999, 'a', 'a');
    CHECK(text != NULL);
    if (text) {
        CHECK(rxMatch("a{1000}", 0, text, sp, 1) == 1);
        CHECK_SPAN(sp[0], 0, 1000);
        CHECK(rxMatch("a{1000}", 0, text + 1, NULL, 0) == 0);
    }
    free(text);
}

static void testProgramLimit(void) {
    Regex* re = NULL;
    RegexError err = {0, 0, NULL};
    const char* pattern = "(?:(?:a{1000}){1000}){1000}";
    CHECK(regexCompile(pattern, strlen(pattern), 0, &re, &err) == EINVAL);
    CHECK(re == NULL && err.message != NULL);
}

int main(void) {
    testBacktrackingBombs();
    testLongText();
    testLongSpans();
    testBigRepeat();
    testProgramLimit();
    return TEST_RESULT();
}