#include "regexInternal.h"

#include <string.h>

void classClear(ClassSet* set) {
    memset(set->bits, 0, sizeof(set->bits));
}

void classAddRange(ClassSet* set, unsigned lo, unsigned hi) {
    for (unsigned c = lo; c <= hi && c < 256; ++c) {
        set->bits[c >> 3] |= (uint8_t)(1u << (c & 7));
    }
}

void classAddSet(ClassSet* dst, const ClassSet* src) {
    for (int i = 0; i < 32; ++i) {
        dst->bits[i] |= src->bits[i];
    }
}

void classInvert(ClassSet* set) {
    for (int i = 0; i < 32; ++i) {
        set->bits[i] = (uint8_t)~set->bits[i];
    }
}

void classFoldCase(ClassSet* set) {
    for (unsigned c = 'a'; c <= 'z'; ++c) {
        if (classHas(set, c) || classHas(set, c - 32)) {
            classAddRange(set, c, c);
            classAddRange(set, c - 32, c - 32);
        }
    }
}

int classAddEscape(ClassSet* set, unsigned letter) {
    ClassSet tmp;
    int negate = letter >= 'A' && letter <= 'Z';
    classClear(&tmp);
    switch (letter | 32) {
        case 'd':
            classAddRange(&tmp, '0', '9');
            break;
        case 'w':
            classAddRange(&tmp, '0', '9');
            classAddRange(&tmp, 'A', 'Z');
            classAddRange(&tmp, 'a', 'z');
            classAddRange(&tmp, '_', '_');
            break;
        case 's':
            classAddRange(&tmp, ' ', ' ');
            classAddRange(&tmp, 9, 13);
            break;
        default:
            return -1;
    }
    if (negate) {
        classInvert(&tmp);
    }
    classAddSet(set, &tmp);
    return 0;
}