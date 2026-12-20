#include "regexInternal.h"

#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define NONE ((size_t)-1)

typedef struct ThreadList {
    int* pcs;
    int* sparse;
    size_t* caps;
    int count;
} ThreadList;

typedef struct Frame {
    int pc; // -1 = restore entry
    int slot;
    size_t old;
} Frame;

typedef struct Vm {
    const Regex* re;
    const char* text;
    size_t length;
    int slots;
    size_t stride;
    ThreadList lists[2];
    Frame* stack;
    size_t* tmp;
    size_t* best;
} Vm;

static bool checkAssert(int kind, const char* text, size_t length, size_t pos) {
    switch (kind) {
        case ASSERT_BEGIN:
            return pos == 0;
        case ASSERT_END:
            return pos == length;
        case ASSERT_BOL:
            return pos == 0 || text[pos - 1] == '\n';
        case ASSERT_EOL:
            return pos == length || text[pos] == '\n';
        default: {
            int before = pos > 0 && classIsWord((unsigned char)text[pos - 1]);
            int after = pos < length && classIsWord((unsigned char)text[pos]);
            return (before != after) == (kind == ASSERT_WORD);
        }
    }
}

static void vmFree(Vm* vm) {
    free(vm->lists[0].pcs);
    free(vm->lists[0].caps);
    free(vm->stack);
}

static int vmInit(Vm* vm, const Regex* re, const char* text, size_t length, int slots) {
    memset(vm, 0, sizeof(*vm));
    vm->re = re;
    vm->text = text;
    vm->length = length;
    vm->slots = slots;
    vm->stride = slots > 0 ? (size_t)slots : 1;

    size_t n = (size_t)re->progLen;
    if (n > (SIZE_MAX / sizeof(size_t) - 2 * vm->stride) / (2 * vm->stride)) {
        return ENOMEM;
    }
    int* ints = (int*)calloc(4 * n, sizeof(int));
    size_t* words = (size_t*)malloc((2 * n * vm->stride + 2 * vm->stride) * sizeof(size_t));
    Frame* stack = (Frame*)malloc((n + 2) * sizeof(Frame));
    if (!ints || !words || !stack) {
        free(ints);
        free(words);
        free(stack);
        return ENOMEM;
    }
    vm->lists[0].pcs = ints;
    vm->lists[1].pcs = ints + n;
    vm->lists[0].sparse = ints + 2 * n;
    vm->lists[1].sparse = ints + 3 * n;
    vm->lists[0].caps = words;
    vm->lists[1].caps = words + n * vm->stride;
    vm->tmp = words + 2 * n * vm->stride;
    vm->best = vm->tmp + vm->stride;
    vm->stack = stack;
    return 0;
}

// Adds pc0 and everything reachable without consuming input. vm->tmp holds the captures and is restored on return.
static void addThread(Vm* vm, ThreadList* list, int pc0, size_t pos) {
    const Inst* prog = vm->re->prog;
    Frame* stack = vm->stack;
    size_t* caps = vm->tmp;
    int top = 0;
    stack[top++] = (Frame){pc0, 0, 0};
    while (top > 0) {
        Frame frame = stack[--top];
        if (frame.pc < 0) {
            caps[frame.slot] = frame.old;
            continue;
        }
        int pc = frame.pc;
        for (;;) {
            if (list->sparse[pc] < list->count && list->pcs[list->sparse[pc]] == pc) {
                break;
            }
            int idx = list->count++;
            list->sparse[pc] = idx;
            list->pcs[idx] = pc;
            const Inst* in = &prog[pc];
            if (in->op == OP_JMP) {
                pc = in->x;
                continue;
            }
            if (in->op == OP_SPLIT) {
                stack[top++] = (Frame){in->y, 0, 0};
                pc = in->x;
                continue;
            }
            if (in->op == OP_SAVE) {
                if (in->x < vm->slots) {
                    stack[top++] = (Frame){-1, in->x, caps[in->x]};
                    caps[in->x] = pos;
                }
                ++pc;
                continue;
            }
            if (in->op == OP_ASSERT) {
                if (checkAssert(in->x, vm->text, vm->length, pos)) {
                    ++pc;
                    continue;
                }
                break;
            }
            memcpy(list->caps + (size_t)idx * vm->stride, caps, (size_t)vm->slots * sizeof(size_t));
            break;
        }
    }
}

// anchored: only start at `start`. full: a match must end at the end of the text.
static int vmRun(const Regex* re, const char* text, size_t length, size_t start, int anchored, int full, RegexSpan* spans, int spanCount) {
    int slots = 0;
    if (spans && spanCount > 0) {
        slots = 2 * (spanCount < re->groupCount + 1 ? spanCount : re->groupCount + 1);
    }
    Vm vm;
    int err = vmInit(&vm, re, text, length, slots);
    if (err != 0) {
        return -err;
    }
    int posix = (re->flags & REGEX_POSIX) != 0;
    int matched = 0;
    ThreadList* clist = &vm.lists[0];
    ThreadList* nlist = &vm.lists[1];

    for (size_t pos = start;; ++pos) {
        if (!matched && (!anchored || pos == start)) {
            for (int i = 0; i < slots; ++i) {
                vm.tmp[i] = NONE;
            }
            addThread(&vm, clist, 0, pos);
        }
        if (clist->count == 0) {
            if (matched || anchored || pos >= length) {
                break;
            }
            continue;
        }
        int c = pos < length ? (unsigned char)text[pos] : -1;
        for (int i = 0; i < clist->count; ++i) {
            int pc = clist->pcs[i];
            const Inst* in = &re->prog[pc];
            const size_t* caps = clist->caps + (size_t)i * vm.stride;
            int ok = 0;
            if (in->op == OP_MATCH) {
                if (full && pos != length) {
                    continue;
                }
                if (slots == 0) {
                    vmFree(&vm);
                    return 1;
                }
                if (!posix) {
                    memcpy(vm.best, caps, (size_t)slots * sizeof(size_t));
                    matched = 1;
                    break;
                }
                if (!matched || caps[0] < vm.best[0] || (caps[0] == vm.best[0] && caps[1] > vm.best[1])) {
                    memcpy(vm.best, caps, (size_t)slots * sizeof(size_t));
                }
                matched = 1;
                continue;
            }
            if (in->op == OP_CHAR) {
                ok = c == in->c;
            } else if (in->op == OP_CLASS) {
                ok = c >= 0 && classHas(&re->classes[in->x], (unsigned)c);
            }
            if (!ok || (posix && matched && caps[0] > vm.best[0])) {
                continue;
            }
            memcpy(vm.tmp, caps, (size_t)slots * sizeof(size_t));
            addThread(&vm, nlist, pc + 1, pos + 1);
        }
        ThreadList* swap = clist;
        clist = nlist;
        nlist = swap;
        nlist->count = 0;
        if (pos >= length) {
            break;
        }
    }

    if (matched && spans) {
        for (int i = 0; i < spanCount; ++i) {
            size_t s = NONE;
            size_t e = NONE;
            if (2 * i + 1 < slots) {
                s = vm.best[2 * i];
                e = vm.best[2 * i + 1];
                if (s == NONE || e == NONE) {
                    s = NONE;
                    e = NONE;
                }
            }
            spans[i].start = s;
            spans[i].end = e;
        }
    }
    vmFree(&vm);
    return matched;
}

int regexMatch(const Regex* regex, const char* text, size_t length, RegexSpan* spans, int spanCount) {
    if (!regex || (!text && length > 0)) {
        return -EINVAL;
    }
    return vmRun(regex, text, length, 0, 1, 1, spans, spanCount);
}

int regexSearch(const Regex* regex, const char* text, size_t length, size_t offset, RegexSpan* spans, int spanCount) {
    if (!regex || (!text && length > 0)) {
        return -EINVAL;
    }
    if (offset > length) {
        return 0;
    }
    return vmRun(regex, text, length, offset, 0, 0, spans, spanCount);
}