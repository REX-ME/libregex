# libregex

Regular expression library for C17, based on a Pike VM (Thompson NFA simulation with captures). Matching never backtracks.

## Properties

- **Time:** O(n * m) for text length n and program length m. With spans, thread captures are copied on every step, which adds a factor proportional to the number of requested span slots.
- **Memory:** allocated per call, proportional to m and the span count, independent of n.
- **Semantics:** leftmost-first (Perl) by default. `REGEX_POSIX` selects the leftmost-longest match. Submatches in POSIX mode are those of the highest-priority thread, not strictly POSIX.
- **Input:** bytes, not UTF-8. `.` matches one byte. Case folding is ASCII only. Pattern and text are passed with a length, so embedded `\0` is allowed.
- **Thread safety:** a compiled `Regex` is immutable. Concurrent calls on the same `Regex` do not share state.
- **Dependencies:** C runtime only. [RCM](https://github.com/REX-ME/REX-ME-CMake-Helpers) is needed at build time.

## Syntax

| Element | Supported |
|---|---|
| Literals, `.` | yes (`.` excludes `\n` unless `REGEX_DOTALL`) |
| Classes | `[abc]`, `[a-z]`, `[^...]`, `]` first in a class is literal, `\d \w \s` inside classes |
| Class escapes | `\d \w \s \D \W \S` |
| Character escapes | `\n \t \r \f \v \0 \xHH`, escaped punctuation |
| Quantifiers | `* + ? {n} {n,} {n,m}`, lazy forms with `?` |
| Groups | `(...)`, `(?:...)`, `(?<name>...)`, `(?P<name>...)` |
| Alternation | `a\|b` |
| Anchors | `^ $ \A \z \b \B` |

`$` without `REGEX_MULTILINE` matches only at the end of the text, not before a trailing `\n`. A `{` that does not start a valid quantifier (`a{,3}`, `a{2`) is a literal.

Rejected at compile time with `EINVAL`, offset and message: backreferences, lookahead and lookbehind, inline flags (`(?i)`), possessive quantifiers, atomic groups, unknown escapes, lazy quantifiers together with `REGEX_POSIX`, duplicate group names.

## Flags

| Flag | Effect |
|---|---|
| `REGEX_ICASE` | ASCII case-insensitive |
| `REGEX_MULTILINE` | `^` and `$` match at line boundaries |
| `REGEX_DOTALL` | `.` matches `\n` |
| `REGEX_POSIX` | leftmost-longest instead of leftmost-first |

## Limits

| Limit | Value |
|---|---|
| Group nesting depth | 200 |
| Capture groups | 255 |
| Repeat count | 1000 |
| Compiled program | 1048576 instructions |

Exceeding a limit makes `regexCompile` return `EINVAL`.

## API

```c
#include <regex/libRegex.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    const char* pattern = "(?<key>\\w+)=(?<value>\\d+)";
    const char* text = "port=8080";

    Regex* re = NULL;
    RegexError err;
    if (regexCompile(pattern, strlen(pattern), 0, &re, &err) != 0) {
        fprintf(stderr, "%s at %zu\n", err.message, err.offset);
        return 1;
    }

    RegexSpan spans[3];
    if (regexSearch(re, text, strlen(text), 0, spans, 3) > 0) {
        printf("%.*s\n", (int)(spans[2].end - spans[2].start), text + spans[2].start);
    }
    regexFree(re);
    return 0;
}
```

| Function | Description |
|---|---|
| `regexCompile(pattern, length, flags, &re, &err)` | Returns 0 or an `errno` value (`EINVAL`, `ENOMEM`). `err` may be `NULL`. |
| `regexFree(re)` | Accepts `NULL`. |
| `regexMatch(re, text, length, spans, spanCount)` | The whole text must match. |
| `regexSearch(re, text, length, offset, spans, spanCount)` | First match at or after `offset`. Anchors and `\b` refer to the whole text, not to `offset`. |
| `regexGroupCount(re)` | Number of capture groups, excluding group 0. |
| `regexGroupIndex(re, name)` | Index of a named group, -1 if unknown. |

`regexMatch` and `regexSearch` return 1 for a match, 0 for no match and `-errno` on error. Test with `> 0`, never as a plain boolean. `spans` may be `NULL`. If `spanCount` exceeds the group count + 1, the remaining spans are set to "unset". Span 0 is the whole match. A group that did not participate has `start == end == (size_t)-1`. Without spans the search stops at the first match.

All other functions return 0 on success.

## Build

Requirements: C17 compiler, CMake 3.31 or newer, RCM (`Target`, `CompilerOptions`, `BuildConfig`).

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -D_LIBREGEX_BUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

Tests are off by default. Without `_LIBREGEX_BUILD_TESTING=ON` no test target exists.

### Targets

| Alias | Type | Output |
|---|---|---|
| `regex::lib` | shared | `libregex.so.<version>` (SONAME `libregex.so.<major>`) / `regex.dll` + `regex.lib` |
| `regex::static` | static | `libregex.a` / `libregex.lib` |
| `regex::object` | object | internal, used by the unit tests |

Version and SONAME come from `project(... VERSION ...)` in the top-level `CMakeLists.txt`.

### Tests

| Label | Content |
|---|---|
| `unit` | character classes and parser, linked against `regex::object` (internal symbols) |
| `api` | compile errors, limits, matching, POSIX mode, linear-time checks, static linkage |

CI runs on Ubuntu with GCC. The tests were also run on Windows locally. The suite is not fuzzed, and no sanitizer runs are part of it.

## Install

There is no installer and no release yet.

### Linux

```
sudo cmake --install build --prefix /usr/local
sudo ldconfig
```

Headers are installed to `<prefix>/include/regex/`.

### Windows

```
cmake --install build --config Release --prefix "C:\libregex"
```

Place `regex.dll` next to the executable or in a directory on `PATH`.

### As a CMake dependency

```cmake
find_package(RCM COMPONENTS GitGet REQUIRED)
rcmGitRepoGet(regex REPO https://github.com/REX-ME/libregex TAG stable SHALLOW)
target_link_libraries(app PRIVATE regex::lib)   # or regex::static
```

The static target defines the linkage macro for consumers, so no extra defines are needed on Windows.

## License

Apache License 2.0, see [LICENSE.md](LICENSE.md).