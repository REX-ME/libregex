#pragma once
#ifndef LIB_REGEX_H
#define LIB_REGEX_H

#include "_regex_export.h"

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif // __cplusplus

typedef struct Regex Regex;

enum {
    REGEX_ICASE = 1,
    REGEX_MULTILINE = 2, // ^ and $ match at line boundaries
    REGEX_DOTALL = 4,     // . matches \n
    REGEX_POSIX = 8, // leftmost-longest instead of leftmost-first
};

typedef struct RegexError {
    int code;            // 0 = none, otherwise an errno value (EINVAL, ENOMEM)
    size_t offset;       // position in the pattern
    const char* message;
} RegexError;

typedef struct RegexSpan {
    size_t start;
    size_t end;   // start == end == (size_t)-1: group did not participate
} RegexSpan;

// error may be NULL. Free with regexFree.
REGEX_API int regexCompile(const char* pattern, size_t length, unsigned flags, Regex** outRegex, RegexError* error);
REGEX_API void regexFree(Regex* regex);

// Number of capture groups, excluding group 0 (the whole match)
REGEX_API int regexGroupCount(const Regex* regex);
// Index of a named group, -1 if unknown
REGEX_API int regexGroupIndex(const Regex* regex, const char* name);

// Both: 1 = match, 0 = no match, negative = -errno.
// spans may be NULL, otherwise it receives groups 0..spanCount-1.
// match: the whole text must match. search: first match at or after offset.
REGEX_API int regexMatch(const Regex* regex, const char* text, size_t length, RegexSpan* spans, int spanCount);
REGEX_API int regexSearch(const Regex* regex, const char* text, size_t length, size_t offset, RegexSpan* spans, int spanCount);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // LIB_REGEX_H