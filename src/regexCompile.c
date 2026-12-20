#include "regexInternal.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

typedef struct Emitter {
    Inst* prog;
    int len;
    int cap;
    ClassSet* classes;
    int classCount;
    int classCap;
    int err;
    const char* message;
} Emitter;

static void emitFail(Emitter* em, int code, const char* message) {
    if (!em->err) {
        em->err = code;
        em->message = message;
    }
}

// Returns the index of the instruction, -1 on error
static int emit(Emitter* em, int op, int c, int x, int y) {
    if (em->err) {
        return -1;
    }
    if (em->len >= REGEX_MAX_PROGRAM) {
        emitFail(em, EINVAL, "pattern too large");
        return -1;
    }
    if (em->len == em->cap) {
        int cap = em->cap ? em->cap * 2 : 64;
        Inst* prog = (Inst*)realloc(em->prog, (size_t)cap * sizeof(Inst));
        if (!prog) {
            emitFail(em, ENOMEM, "out of memory");
            return -1;
        }
        em->prog = prog;
        em->cap = cap;
    }
    Inst* in = &em->prog[em->len];
    in->op = (uint8_t)op;
    in->c = (uint8_t)c;
    in->x = x;
    in->y = y;
    return em->len++;
}

static void emitClass(Emitter* em, const ClassSet* set) {
    if (em->err) {
        return;
    }
    if (em->classCount == em->classCap) {
        int cap = em->classCap ? em->classCap * 2 : 8;
        ClassSet* classes = (ClassSet*)realloc(em->classes, (size_t)cap * sizeof(ClassSet));
        if (!classes) {
            emitFail(em, ENOMEM, "out of memory");
            return;
        }
        em->classes = classes;
        em->classCap = cap;
    }
    em->classes[em->classCount] = *set;
    if (emit(em, OP_CLASS, 0, em->classCount, 0) >= 0) {
        ++em->classCount;
    }
}

static void emitNode(Emitter* em, const Node* node);

static void emitAlt(Emitter* em, const Node* node) {
    int jumpChain = -1;
    for (const Node* branch = node->child; branch; branch = branch->sibling) {
        if (!branch->sibling) {
            emitNode(em, branch);
            break;
        }
        int split = emit(em, OP_SPLIT, 0, 0, 0);
        if (split < 0) {
            return;
        }
        em->prog[split].x = split + 1;
        emitNode(em, branch);
        int jump = emit(em, OP_JMP, 0, jumpChain, 0);
        if (jump < 0) {
            return;
        }
        jumpChain = jump;
        em->prog[split].y = em->len;
    }
    while (jumpChain >= 0) {
        int next = em->prog[jumpChain].x;
        em->prog[jumpChain].x = em->len;
        jumpChain = next;
    }
}

static void emitRepeat(Emitter* em, const Node* node) {
    const Node* body = node->child;
    for (int i = 0; i < node->min && !em->err; ++i) {
        emitNode(em, body);
    }
    if (node->max < 0) {
        int split = emit(em, OP_SPLIT, 0, 0, 0);
        if (split < 0) {
            return;
        }
        emitNode(em, body);
        if (emit(em, OP_JMP, 0, split, 0) < 0) {
            return;
        }
        em->prog[split].x = node->lazy ? em->len : split + 1;
        em->prog[split].y = node->lazy ? split + 1 : em->len;
        return;
    }
    // optional copies, the exit field of each split is chained and patched at the end
    int chain = -1;
    for (int i = node->min; i < node->max; ++i) {
        int split = emit(em, OP_SPLIT, 0, 0, 0);
        if (split < 0) {
            return;
        }
        if (node->lazy) {
            em->prog[split].x = chain;
            em->prog[split].y = split + 1;
        } else {
            em->prog[split].x = split + 1;
            em->prog[split].y = chain;
        }
        chain = split;
        emitNode(em, body);
    }
    while (chain >= 0) {
        int* exit = node->lazy ? &em->prog[chain].x : &em->prog[chain].y;
        int next = *exit;
        *exit = em->len;
        chain = next;
    }
}

static void emitNode(Emitter* em, const Node* node) {
    if (em->err) {
        return;
    }
    switch (node->type) {
        case NODE_CHAR:
            emit(em, OP_CHAR, node->value, 0, 0);
            break;
        case NODE_CLASS:
            emitClass(em, node->set);
            break;
        case NODE_CAT:
            for (const Node* child = node->child; child; child = child->sibling) {
                emitNode(em, child);
            }
            break;
        case NODE_ALT:
            emitAlt(em, node);
            break;
        case NODE_GROUP:
            if (node->value >= 0) {
                emit(em, OP_SAVE, 0, 2 * node->value, 0);
                emitNode(em, node->child);
                emit(em, OP_SAVE, 0, 2 * node->value + 1, 0);
            } else {
                emitNode(em, node->child);
            }
            break;
        case NODE_REPEAT:
            emitRepeat(em, node);
            break;
        case NODE_ASSERT:
            emit(em, OP_ASSERT, 0, node->value, 0);
            break;
    }
}

static int reportError(RegexError* error, int code, size_t offset, const char* message) {
    if (error) {
        error->code = code;
        error->offset = offset;
        error->message = message;
    }
    return code;
}

int regexCompile(const char* pattern, size_t length, unsigned flags, Regex** outRegex, RegexError* error) {
    if (error) {
        error->code = 0;
        error->offset = 0;
        error->message = NULL;
    }
    if (!outRegex || (!pattern && length > 0)) {
        return reportError(error, EINVAL, 0, "invalid argument");
    }
    *outRegex = NULL;
    if (flags & ~(unsigned)REGEX_ALL_FLAGS) {
        return reportError(error, EINVAL, 0, "unknown flags");
    }

    Ast ast;
    int code = astParse(pattern, length, flags, &ast, error);
    if (code != 0) {
        return code;
    }

    Emitter em;
    memset(&em, 0, sizeof(em));
    emit(&em, OP_SAVE, 0, 0, 0);
    emitNode(&em, ast.root);
    emit(&em, OP_SAVE, 0, 1, 0);
    emit(&em, OP_MATCH, 0, 0, 0);

    Regex* regex = em.err ? NULL : (Regex*)calloc(1, sizeof(Regex));
    if (!regex) {
        if (!em.err) {
            emitFail(&em, ENOMEM, "out of memory");
        }
        free(em.prog);
        free(em.classes);
        astFree(&ast);
        return reportError(error, em.err, 0, em.message);
    }
    regex->prog = em.prog;
    regex->progLen = em.len;
    regex->classes = em.classes;
    regex->classCount = em.classCount;
    regex->groupCount = ast.groupCount;
    regex->names = ast.names;
    regex->flags = flags;
    ast.names = NULL;
    astFree(&ast);
    *outRegex = regex;
    return 0;
}

void regexFree(Regex* regex) {
    if (!regex) {
        return;
    }
    if (regex->names) {
        for (int i = 0; i <= regex->groupCount; ++i) {
            free(regex->names[i]);
        }
        free(regex->names);
    }
    free(regex->prog);
    free(regex->classes);
    free(regex);
}

int regexGroupCount(const Regex* regex) {
    return regex ? regex->groupCount : 0;
}

int regexGroupIndex(const Regex* regex, const char* name) {
    if (!regex || !name) {
        return -1;
    }
    for (int i = 1; i <= regex->groupCount; ++i) {
        if (regex->names[i] && strcmp(regex->names[i], name) == 0) {
            return i;
        }
    }
    return -1;
}