#pragma once
#ifndef TEST_UTIL_H
#define TEST_UTIL_H

#include "../include/regex/libRegex.h"

#include <stdio.h>
#include <string.h>

#define NO_SPAN ((size_t)-1)

static inline int* failureCounter(void) {
    static int failures = 0;
    return &failures;
}

#define CHECK(cond)                                                                  \
    do {                                                                             \
        if (!(cond)) {                                                               \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            ++*failureCounter();                                                     \
        }                                                                            \
    } while (0)

#define CHECK_SPAN(span, a, b) CHECK((span).start == (size_t)(a) && (span).end == (size_t)(b))

#define TEST_RESULT() (*failureCounter() == 0 ? 0 : 1)

// Compiles, runs, frees. Returns -1000 if the pattern does not compile.
static inline int rxRun(const char* pattern, unsigned flags, const char* text, int full, RegexSpan* spans, int spanCount) {
    Regex* re = NULL;
    if (regexCompile(pattern, strlen(pattern), flags, &re, NULL) != 0) {
        return -1000;
    }
    size_t length = strlen(text);
    int rc = full ? regexMatch(re, text, length, spans, spanCount) : regexSearch(re, text, length, 0, spans, spanCount);
    regexFree(re);
    return rc;
}

static inline int rxSearch(const char* pattern, unsigned flags, const char* text, RegexSpan* spans, int spanCount) {
    return rxRun(pattern, flags, text, 0, spans, spanCount);
}

static inline int rxMatch(const char* pattern, unsigned flags, const char* text, RegexSpan* spans, int spanCount) {
    return rxRun(pattern, flags, text, 1, spans, spanCount);
}

#endif // TEST_UTIL_H