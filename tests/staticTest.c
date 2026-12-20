#include "testUtil.h"

int main(void) {
    Regex* re = NULL;
    RegexSpan sp[2];
    const char* pattern = "(\\w+)@";
    const char* text = "mail: me@host";

    CHECK(regexCompile(pattern, strlen(pattern), 0, &re, NULL) == 0);
    CHECK(regexGroupCount(re) == 1);
    CHECK(regexSearch(re, text, strlen(text), 0, sp, 2) == 1);
    CHECK_SPAN(sp[0], 6, 9);
    CHECK_SPAN(sp[1], 6, 8);
    regexFree(re);
    return TEST_RESULT();
}