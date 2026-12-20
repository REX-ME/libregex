#include "regexInternal.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

typedef struct Parser {
    const char* start;
    const char* p;
    const char* end;
    unsigned flags;
    int depth;
    int failed;
    int code;
    size_t offset;
    const char* message;
    Ast* ast;
} Parser;

typedef enum EscKind {
    ESC_ERROR,
    ESC_CHAR,
    ESC_CLASS,
    ESC_ASSERT,
} EscKind;

static Node* parseAlt(Parser* ps);

static bool isDigit(int c) {
    return c >= '0' && c <= '9';
}

static Node* fail(Parser* ps, int code, const char* message) {
    if (!ps->failed) {
        ps->failed = 1;
        ps->code = code;
        ps->offset = (size_t)(ps->p - ps->start);
        ps->message = message;
    }
    return NULL;
}

static Node* newNode(Parser* ps, NodeType type) {
    Node* node = (Node*)calloc(1, sizeof(Node));
    if (!node) {
        return fail(ps, ENOMEM, "out of memory");
    }
    node->type = type;
    node->next = ps->ast->all;
    return node;
}

static Node* classNode(Parser* ps, const ClassSet* set) {
    Node* node = newNode(ps, NODE_CLASS);
    if (!node) {
        return NULL;
    }
    node->set = (ClassSet*)malloc(sizeof(ClassSet));
    if (!node->set) {
        return fail(ps, ENOMEM, "out of memory");
    }
    *node->set = *set;
    return node;
}

static Node* charNode(Parser* ps, unsigned c) {
    if ((ps->flags & REGEX_ICASE) && (c | 32) >= 'a' && (c | 32) <= 'z') {
        ClassSet set;
        classClear(&set);
        classAddRange(&set, c, c);
        classFoldCase(&set);
        return classNode(ps, &set);
    }
    Node* node = newNode(ps, NODE_CHAR);
    if (node) {
        node->value = (int)c;
    }
    return node;
}

static Node* assertNode(Parser* ps, int kind) {
    Node* node = newNode(ps, NODE_ASSERT);
    if (node) {
        node->value = kind;
    }
    return node;
}

static int hexValue(int c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

// ps->p points at the backslash
static EscKind parseEscape(Parser* ps, int inClass, unsigned* ch, ClassSet* set, int* kind) {
    const char* escStart = ps->p;
    ++ps->p;
    if (ps->p >= ps->end) {
        fail(ps, EINVAL, "trailing backslash");
        return ESC_ERROR;
    }
    unsigned char c = (unsigned char)*ps->p++;
    classClear(set);
    if (classAddEscape(set, c) == 0) {
        return ESC_CLASS;
    }
    switch (c) {
        case 'n':
            *ch = '\n';
            return ESC_CHAR;
        case 't':
            *ch = '\t';
            return ESC_CHAR;
        case 'r':
            *ch = '\r';
            return ESC_CHAR;
        case 'f':
            *ch = '\f';
            return ESC_CHAR;
        case 'v':
            *ch = '\v';
            return ESC_CHAR;
        case '0':
            *ch = 0;
            return ESC_CHAR;
        case 'x': {
            int value = 0;
            for (int i = 0; i < 2; ++i) {
                int h = ps->p < ps->end ? hexValue((unsigned char)*ps->p) : -1;
                if (h < 0) {
                    fail(ps, EINVAL, "invalid hex escape");
                    return ESC_ERROR;
                }
                value = value * 16 + h;
                ++ps->p;
            }
            *ch = (unsigned)value;
            return ESC_CHAR;
        }
        case 'b':
            if (inClass) {
                *ch = 8;
                return ESC_CHAR;
            }
            *kind = ASSERT_WORD;
            return ESC_ASSERT;
        case 'B':
        case 'A':
        case 'z':
            if (inClass) {
                ps->p = escStart;
                fail(ps, EINVAL, "assertion not allowed in a class");
                return ESC_ERROR;
            }
            *kind = c == 'B' ? ASSERT_NOT_WORD : (c == 'A' ? ASSERT_BEGIN : ASSERT_END);
            return ESC_ASSERT;
        default:
            break;
    }
    if (classIsWord(c)) {
        ps->p = escStart;
        fail(ps, EINVAL, "unknown or unsupported escape");
        return ESC_ERROR;
    }
    *ch = c;
    return ESC_CHAR;
}

// 0 = no bounds here (p unchanged), 1 = ok, -1 = error
static int parseBounds(Parser* ps, int* min, int* max) {
    const char* q = ps->p + 1;
    int lo = 0;
    int hi = -1;
    if (q >= ps->end || !isDigit(*q)) {
        return 0;
    }
    while (q < ps->end && isDigit(*q)) {
        if (lo <= REGEX_MAX_REPEAT) {
            lo = lo * 10 + (*q - '0');
        }
        ++q;
    }
    if (q < ps->end && *q == '}') {
        hi = lo;
    } else if (q < ps->end && *q == ',') {
        ++q;
        if (q < ps->end && isDigit(*q)) {
            hi = 0;
            while (q < ps->end && isDigit(*q)) {
                if (hi <= REGEX_MAX_REPEAT) {
                    hi = hi * 10 + (*q - '0');
                }
                ++q;
            }
        }
        if (q >= ps->end || *q != '}') {
            return 0;
        }
    } else {
        return 0;
    }
    if (lo > REGEX_MAX_REPEAT || hi > REGEX_MAX_REPEAT) {
        fail(ps, EINVAL, "repeat count too large");
        return -1;
    }
    if (hi >= 0 && hi < lo) {
        fail(ps, EINVAL, "invalid repeat range");
        return -1;
    }
    ps->p = q + 1;
    *min = lo;
    *max = hi;
    return 1;
}

static int parseQuantifier(Parser* ps, int* min, int* max) {
    if (ps->p >= ps->end) {
        return 0;
    }
    switch (*ps->p) {
        case '*':
            *min = 0;
            *max = -1;
            ++ps->p;
            return 1;
        case '+':
            *min = 1;
            *max = -1;
            ++ps->p;
            return 1;
        case '?':
            *min = 0;
            *max = 1;
            ++ps->p;
            return 1;
        case '{':
            return parseBounds(ps, min, max);
        default:
            return 0;
    }
}

static Node* parseClass(Parser* ps) {
    ClassSet set;
    int negate = 0;
    int first = 1;
    classClear(&set);
    ++ps->p;
    if (ps->p < ps->end && *ps->p == '^') {
        negate = 1;
        ++ps->p;
    }
    for (;;) {
        if (ps->p >= ps->end) {
            return fail(ps, EINVAL, "unterminated character class");
        }
        unsigned char c = (unsigned char)*ps->p;
        if (c == ']' && !first) {
            ++ps->p;
            break;
        }
        first = 0;
        unsigned lo = c;
        ClassSet esc;
        int kind = 0;
        if (c == '\\') {
            EscKind k = parseEscape(ps, 1, &lo, &esc, &kind);
            if (k == ESC_ERROR) {
                return NULL;
            }
            if (k == ESC_CLASS) {
                classAddSet(&set, &esc);
                continue;
            }
        } else {
            ++ps->p;
        }
        if (ps->p + 1 < ps->end && *ps->p == '-' && ps->p[1] != ']') {
            unsigned hi = 0;
            ++ps->p;
            if (*ps->p == '\\') {
                if (parseEscape(ps, 1, &hi, &esc, &kind) != ESC_CHAR) {
                    return fail(ps, EINVAL, "invalid character range");
                }
            } else {
                hi = (unsigned char)*ps->p++;
            }
            if (hi < lo) {
                return fail(ps, EINVAL, "invalid character range");
            }
            classAddRange(&set, lo, hi);
        } else {
            classAddRange(&set, lo, lo);
        }
    }
    if (ps->flags & REGEX_ICASE) {
        classFoldCase(&set);
    }
    if (negate) {
        classInvert(&set);
    }
    return classNode(ps, &set);
}

static int addGroup(Parser* ps, const char* name, size_t nameLen) {
    Ast* ast = ps->ast;
    char* copy = NULL;
    if (ast->groupCount >= REGEX_MAX_GROUPS) {
        fail(ps, EINVAL, "too many groups");
        return -1;
    }
    if (name) {
        for (int i = 1; i <= ast->groupCount; ++i) {
            if (ast->names[i] && strlen(ast->names[i]) == nameLen && memcmp(ast->names[i], name, nameLen) == 0) {
                fail(ps, EINVAL, "duplicate group name");
                return -1;
            }
        }
        copy = (char*)malloc(nameLen + 1);
        if (!copy) {
            fail(ps, ENOMEM, "out of memory");
            return -1;
        }
        memcpy(copy, name, nameLen);
        copy[nameLen] = '\0';
    }
    char** names = (char**)realloc(ast->names, ((size_t)ast->groupCount + 2) * sizeof(char*));
    if (!names) {
        free(copy);
        fail(ps, ENOMEM, "out of memory");
        return -1;
    }
    ast->names = names;
    ++ast->groupCount;
    names[ast->groupCount] = copy;
    return ast->groupCount;
}

static Node* parseGroup(Parser* ps) {
    int capture = 1;
    int index = -1;
    const char* name = NULL;
    size_t nameLen = 0;
    ++ps->p;
    if (ps->p < ps->end && *ps->p == '?') {
        ++ps->p;
        if (ps->p < ps->end && *ps->p == ':') {
            capture = 0;
            ++ps->p;
        } else {
            if (ps->p < ps->end && *ps->p == 'P') {
                ++ps->p;
            }
            if (ps->p + 1 < ps->end && *ps->p == '<' && ps->p[1] != '=' && ps->p[1] != '!') {
                ++ps->p;
                name = ps->p;
                while (ps->p < ps->end && classIsWord((unsigned char)*ps->p)) {
                    ++ps->p;
                }
                nameLen = (size_t)(ps->p - name);
                if (nameLen == 0 || isDigit(*name) || ps->p >= ps->end || *ps->p != '>') {
                    return fail(ps, EINVAL, "invalid group name");
                }
                ++ps->p;
            } else {
                return fail(ps, EINVAL, "unsupported group construct");
            }
        }
    }
    if (capture) {
        index = addGroup(ps, name, nameLen);
        if (index < 0) {
            return NULL;
        }
    }
    Node* group = newNode(ps, NODE_GROUP);
    if (!group) {
        return NULL;
    }
    group->value = index;
    group->child = parseAlt(ps);
    if (!group->child) {
        return NULL;
    }
    if (ps->p >= ps->end || *ps->p != ')') {
        return fail(ps, EINVAL, "missing )");
    }
    ++ps->p;
    return group;
}

static Node* parseAtom(Parser* ps) {
    unsigned char c = (unsigned char)*ps->p;
    switch (c) {
        case '(':
            return parseGroup(ps);
        case '[':
            return parseClass(ps);
        case '.': {
            ClassSet set;
            classClear(&set);
            classAddRange(&set, 0, 255);
            if (!(ps->flags & REGEX_DOTALL)) {
                classClear(&set);
                classAddRange(&set, 0, 9);
                classAddRange(&set, 11, 255);
            }
            ++ps->p;
            return classNode(ps, &set);
        }
        case '^':
            ++ps->p;
            return assertNode(ps, (ps->flags & REGEX_MULTILINE) ? ASSERT_BOL : ASSERT_BEGIN);
        case '$':
            ++ps->p;
            return assertNode(ps, (ps->flags & REGEX_MULTILINE) ? ASSERT_EOL : ASSERT_END);
        case '*':
        case '+':
        case '?':
            return fail(ps, EINVAL, "nothing to repeat");
        case '{': {
            int min;
            int max;
            int r = parseBounds(ps, &min, &max);
            if (r < 0) {
                return NULL;
            }
            if (r > 0) {
                return fail(ps, EINVAL, "nothing to repeat");
            }
            ++ps->p;
            return charNode(ps, '{');
        }
        case '\\': {
            unsigned ch = 0;
            int kind = 0;
            ClassSet set;
            EscKind k = parseEscape(ps, 0, &ch, &set, &kind);
            if (k == ESC_ERROR) {
                return NULL;
            }
            if (k == ESC_CLASS) {
                if (ps->flags & REGEX_ICASE) {
                    classFoldCase(&set);
                }
                return classNode(ps, &set);
            }
            if (k == ESC_ASSERT) {
                return assertNode(ps, kind);
            }
            return charNode(ps, ch);
        }
        default:
            ++ps->p;
            return charNode(ps, c);
    }
}

static Node* parseRepeat(Parser* ps) {
    Node* atom = parseAtom(ps);
    if (!atom) {
        return NULL;
    }
    int min = 0;
    int max = 0;
    int q = parseQuantifier(ps, &min, &max);
    if (q < 0) {
        return NULL;
    }
    if (q == 0) {
        return atom;
    }
    Node* rep = newNode(ps, NODE_REPEAT);
    if (!rep) {
        return NULL;
    }
    rep->child = atom;
    rep->min = min;
    rep->max = max;
    if (ps->p < ps->end && *ps->p == '?') {
        if (ps->flags & REGEX_POSIX) {
            return fail(ps, EINVAL, "lazy quantifiers are not allowed with REGEX_POSIX");
        }
        rep->lazy = 1;
        ++ps->p;
    } else if (ps->p < ps->end && *ps->p == '+') {
        return fail(ps, EINVAL, "possessive quantifiers are not supported");
    }
    return rep;
}

static Node* parseCat(Parser* ps) {
    Node* cat = newNode(ps, NODE_CAT);
    if (!cat) {
        return NULL;
    }
    Node** tail = &cat->child;
    while (ps->p < ps->end && *ps->p != '|' && *ps->p != ')') {
        Node* item = parseRepeat(ps);
        if (!item) {
            return NULL;
        }
        *tail = item;
        tail = &item->sibling;
    }
    return cat;
}

static Node* parseAlt(Parser* ps) {
    if (++ps->depth > REGEX_MAX_DEPTH) {
        return fail(ps, EINVAL, "pattern nested too deeply");
    }
    Node* alt = newNode(ps, NODE_ALT);
    if (!alt) {
        return NULL;
    }
    Node** tail = &alt->child;
    for (;;) {
        Node* branch = parseCat(ps);
        if (!branch) {
            return NULL;
        }
        *tail = branch;
        tail = &branch->sibling;
        if (ps->p < ps->end && *ps->p == '|') {
            ++ps->p;
            continue;
        }
        break;
    }
    --ps->depth;
    return alt;
}

void astFree(Ast* ast) {
    Node* node = ast->all;
    while (node) {
        Node* next = node->next;
        free(node->set);
        free(node);
        node = next;
    }
    if (ast->names) {
        for (int i = 0; i <= ast->groupCount; ++i) {
            free(ast->names[i]);
        }
        free(ast->names);
    }
    memset(ast, 0, sizeof(*ast));
}

int astParse(const char* pattern, size_t length, unsigned flags, Ast* ast, RegexError* error) {
    Parser ps;
    memset(&ps, 0, sizeof(ps));
    memset(ast, 0, sizeof(*ast));
    ps.start = pattern;
    ps.p = pattern;
    ps.end = pattern + length;
    ps.flags = flags;
    ps.ast = ast;

    Node* root = NULL;
    ast->names = (char**)calloc(1, sizeof(char*));
    if (!ast->names) {
        fail(&ps, ENOMEM, "out of memory");
    } else {
        root = parseAlt(&ps);
        if (root && ps.p < ps.end) {
            fail(&ps, EINVAL, "unmatched )");
            root = NULL;
        }
    }
    if (!root) {
        if (error) {
            error->code = ps.code;
            error->offset = ps.offset;
            error->message = ps.message;
        }
        astFree(ast);
        return ps.code;
    }
    ast->root = root;
    return 0;
}