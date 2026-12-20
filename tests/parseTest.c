#include "regexInternal.h"
#include "testUtil.h"

#include <errno.h>

#define ANY ((size_t)-1)

typedef struct ErrorCase {
    const char* pattern;
    unsigned flags;
    size_t offset;
} ErrorCase;

static const ErrorCase errorCases[] = {
    {"(", 0, 1},
    {"a)", 0, 1},
    {")", 0, 0},
    {"[", 0, 1},
    {"[a", 0, 2},
    {"[z-a]", 0, ANY},
    {"[\\A]", 0, 1},
    {"a{2,1}", 0, 1},
    {"a{1001}", 0, ANY},
    {"{1}", 0, ANY},
    {"\\q", 0, 0},
    {"\\1", 0, 0},
    {"\\k<a>", 0, 0},
    {"a\\", 0, 2},
    {"\\x4", 0, ANY},
    {"\\xZZ", 0, ANY},
    {"*a", 0, 0},
    {"+", 0, 0},
    {"?", 0, 0},
    {"a**", 0, 2},
    {"a*+", 0, 2},
    {"a++", 0, 2},
    {"(?=a)", 0, 2},
    {"(?!a)", 0, 2},
    {"(?<=a)", 0, 2},
    {"(?<!a)", 0, ANY},
    {"(?i)", 0, 2},
    {"(?P=n)", 0, ANY},
    {"(?:", 0, ANY},
    {"(?<n", 0, ANY},
    {"(?<>a)", 0, ANY},
    {"(?<1a>a)", 0, ANY},
    {"(?<n>a)(?<n>b)", 0, ANY},
    {"a*?", REGEX_POSIX, ANY},
    {"a+?", REGEX_POSIX, ANY},
    {"a??", REGEX_POSIX, ANY},
    {"a{1,2}?", REGEX_POSIX, ANY},
};

static const char* const validCases[] = {
    "", "a|", "|a", "()", "(?:)", "a{,3}", "a{2", "a{", "{", "}", "]", "[]a]", "[^]a]", "[a-]",
    "[\\b]", "[\\d\\s]", "[\\x41-\\x5a]", "[a-\\x7a]", "\\.", "\\#", "\\/", "\\$", "\\-", "\\0",
    "\\bfoo\\B", "\\A\\z", "^$", "(?<n>a)", "(?P<n>a)", "(a|b)+?", "a{2,3}?", "a??",
};

static void testErrors(void) {
    for (size_t i = 0; i < sizeof(errorCases) / sizeof(errorCases[0]); ++i) {
        const ErrorCase* c = &errorCases[i];
        Ast ast;
        RegexError err = {0, 0, NULL};
        int rc = astParse(c->pattern, strlen(c->pattern), c->flags, &ast, &err);
        if (rc != EINVAL || err.code != EINVAL || !err.message || (c->offset != ANY && err.offset != c->offset)) {
            fprintf(stderr, "pattern '%s': rc=%d code=%d offset=%zu\n", c->pattern, rc, err.code, err.offset);
            ++*failureCounter();
        }
        if (rc == 0) {
            astFree(&ast);
        }
    }
}

static void testValid(void) {
    for (size_t i = 0; i < sizeof(validCases) / sizeof(validCases[0]); ++i) {
        Ast ast;
        RegexError err = {0, 0, NULL};
        int rc = astParse(validCases[i], strlen(validCases[i]), 0, &ast, &err);
        if (rc != 0) {
            fprintf(stderr, "pattern '%s' rejected: %s at %zu\n", validCases[i], err.message ? err.message : "?", err.offset);
            ++*failureCounter();
        } else {
            astFree(&ast);
        }
    }
}

static void testGroups(void) {
    Ast ast;
    const char* pattern = "(a)(?:b)(?<n>c)";
    CHECK(astParse(pattern, strlen(pattern), 0, &ast, NULL) == 0);
    CHECK(ast.groupCount == 2);
    CHECK(ast.names[0] == NULL && ast.names[1] == NULL);
    CHECK(ast.names[2] && strcmp(ast.names[2], "n") == 0);
    CHECK(ast.root && ast.root->type == NODE_ALT);
    astFree(&ast);
}

static void testStructure(void) {
    Ast ast;

    CHECK(astParse("a", 1, 0, &ast, NULL) == 0);
    CHECK(ast.root->child->child->type == NODE_CHAR);
    astFree(&ast);

    CHECK(astParse("a", 1, REGEX_ICASE, &ast, NULL) == 0);
    CHECK(ast.root->child->child->type == NODE_CLASS);
    astFree(&ast);

    CHECK(astParse("1", 1, REGEX_ICASE, &ast, NULL) == 0);
    CHECK(ast.root->child->child->type == NODE_CHAR);
    astFree(&ast);

    CHECK(astParse("a{2,3}?", 7, 0, &ast, NULL) == 0);
    {
        const Node* rep = ast.root->child->child;
        CHECK(rep->type == NODE_REPEAT && rep->min == 2 && rep->max == 3 && rep->lazy == 1);
    }
    astFree(&ast);

    CHECK(astParse("a*", 2, 0, &ast, NULL) == 0);
    {
        const Node* rep = ast.root->child->child;
        CHECK(rep->type == NODE_REPEAT && rep->min == 0 && rep->max == -1 && rep->lazy == 0);
    }
    astFree(&ast);

    CHECK(astParse("^", 1, 0, &ast, NULL) == 0);
    CHECK(ast.root->child->child->type == NODE_ASSERT && ast.root->child->child->value == ASSERT_BEGIN);
    astFree(&ast);

    CHECK(astParse("^", 1, REGEX_MULTILINE, &ast, NULL) == 0);
    CHECK(ast.root->child->child->value == ASSERT_BOL);
    astFree(&ast);
}

int main(void) {
    testErrors();
    testValid();
    testGroups();
    testStructure();
    return TEST_RESULT();
}