#pragma once
#ifndef REGEX_INTERNAL_H
#define REGEX_INTERNAL_H

#include "regex/libRegex.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define REGEX_MAX_DEPTH 200
#define REGEX_MAX_GROUPS 255
#define REGEX_MAX_REPEAT 1000
#define REGEX_MAX_PROGRAM (1 << 20)
#define REGEX_ALL_FLAGS (REGEX_ICASE | REGEX_MULTILINE | REGEX_DOTALL | REGEX_POSIX)

typedef struct ClassSet {
    uint8_t bits[32];
} ClassSet;

static inline bool classHas(const ClassSet* set, unsigned c) {
    return (set->bits[c >> 3] >> (c & 7)) & 1;
}

static inline bool classIsWord(unsigned c) {
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
}

void classClear(ClassSet* set);
void classAddRange(ClassSet* set, unsigned lo, unsigned hi);
void classAddSet(ClassSet* dst, const ClassSet* src);
void classInvert(ClassSet* set);
void classFoldCase(ClassSet* set);
// d w s D W S; returns 0 on success, -1 for any other letter
int classAddEscape(ClassSet* set, unsigned letter);

typedef enum NodeType {
    NODE_CHAR,
    NODE_CLASS,
    NODE_CAT,
    NODE_ALT,
    NODE_GROUP,
    NODE_REPEAT,
    NODE_ASSERT,
} NodeType;

typedef struct Node {
    NodeType type;
    struct Node* child;
    struct Node* sibling;
    struct Node* next; // allocation list
    ClassSet* set;
    int value; // CHAR: byte, GROUP: capture index or -1, ASSERT: kind
    int min;
    int max; // -1 = unbounded
    int lazy;
} Node;

typedef struct Ast {
    Node* root;
    Node* all;
    int groupCount;
    char** names; // index 0..groupCount, NULL = unnamed
} Ast;

// Returns 0 or an errno value. On failure the Ast is already freed.
int astParse(const char* pattern, size_t length, unsigned flags, Ast* ast, RegexError* error);
void astFree(Ast* ast);

enum {
    ASSERT_BEGIN,
    ASSERT_END,
    ASSERT_BOL,
    ASSERT_EOL,
    ASSERT_WORD,
    ASSERT_NOT_WORD
};

enum {
    OP_CHAR,   // c
    OP_CLASS,  // x = class index
    OP_SPLIT,  // x preferred, y alternative
    OP_JMP,    // x
    OP_SAVE,   // x = slot
    OP_ASSERT, // x = kind
    OP_MATCH
};

typedef struct Inst {
    uint8_t op;
    uint8_t c;
    int x;
    int y;
} Inst;

struct Regex {
    Inst* prog;
    int progLen;
    ClassSet* classes;
    int classCount;
    int groupCount;
    char** names;
    unsigned flags;
};

#endif // REGEX_INTERNAL_H