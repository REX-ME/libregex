#include "regexInternal.h"
#include "testUtil.h"

static int countSet(const ClassSet* set) {
    int n = 0;
    for (unsigned c = 0; c < 256; ++c) {
        n += classHas(set, c) ? 1 : 0;
    }
    return n;
}

static void testRange(void) {
    ClassSet s;
    classClear(&s);
    CHECK(countSet(&s) == 0);
    classAddRange(&s, 'a', 'c');
    CHECK(classHas(&s, 'a') && classHas(&s, 'c'));
    CHECK(!classHas(&s, 'd') && !classHas(&s, '`'));
    CHECK(countSet(&s) == 3);
    classAddRange(&s, 250, 1000);
    CHECK(classHas(&s, 255));
    CHECK(countSet(&s) == 9);
}

static void testInvertAndUnion(void) {
    ClassSet s;
    ClassSet t;
    classClear(&s);
    classInvert(&s);
    CHECK(countSet(&s) == 256);
    classInvert(&s);
    CHECK(countSet(&s) == 0);

    classAddRange(&s, 'a', 'b');
    classClear(&t);
    classAddRange(&t, 'b', 'c');
    classAddSet(&s, &t);
    CHECK(countSet(&s) == 3);
    classInvert(&s);
    CHECK(countSet(&s) == 253);
}

static void testFoldCase(void) {
    ClassSet s;
    classClear(&s);
    classAddRange(&s, 'a', 'a');
    classAddRange(&s, 'Z', 'Z');
    classAddRange(&s, '1', '1');
    classFoldCase(&s);
    CHECK(classHas(&s, 'A') && classHas(&s, 'a') && classHas(&s, 'z') && classHas(&s, 'Z'));
    CHECK(classHas(&s, '1'));
    CHECK(!classHas(&s, '@') && !classHas(&s, '['));
    CHECK(countSet(&s) == 5);
}

static void testEscapes(void) {
    ClassSet s;

    classClear(&s);
    CHECK(classAddEscape(&s, 'd') == 0);
    CHECK(countSet(&s) == 10 && classHas(&s, '0') && classHas(&s, '9'));

    classClear(&s);
    CHECK(classAddEscape(&s, 'D') == 0);
    CHECK(countSet(&s) == 246 && !classHas(&s, '5') && classHas(&s, 'a') && classHas(&s, 0));

    classClear(&s);
    CHECK(classAddEscape(&s, 'w') == 0);
    CHECK(countSet(&s) == 63 && classHas(&s, '_') && classHas(&s, 'Z') && !classHas(&s, '-'));

    classClear(&s);
    CHECK(classAddEscape(&s, 'W') == 0);
    CHECK(countSet(&s) == 193);

    classClear(&s);
    CHECK(classAddEscape(&s, 's') == 0);
    CHECK(countSet(&s) == 6);
    CHECK(classHas(&s, ' ') && classHas(&s, '\t') && classHas(&s, '\n') && classHas(&s, '\v') && classHas(&s, '\f') && classHas(&s, '\r'));
    CHECK(!classHas(&s, 'a'));

    classClear(&s);
    CHECK(classAddEscape(&s, 'S') == 0);
    CHECK(countSet(&s) == 250);

    // unknown letters leave the set unchanged
    classClear(&s);
    CHECK(classAddEscape(&s, 'x') == -1);
    CHECK(classAddEscape(&s, 'n') == -1);
    CHECK(classAddEscape(&s, '1') == -1);
    CHECK(countSet(&s) == 0);

    // adds to an existing set
    classAddRange(&s, 'x', 'x');
    CHECK(classAddEscape(&s, 'd') == 0);
    CHECK(countSet(&s) == 11);
}

static void testIsWord(void) {
    CHECK(classIsWord('_') && classIsWord('a') && classIsWord('Z') && classIsWord('5'));
    CHECK(!classIsWord('-') && !classIsWord(' ') && !classIsWord(0x80));
}

int main(void) {
    testRange();
    testInvertAndUnion();
    testFoldCase();
    testEscapes();
    testIsWord();
    return TEST_RESULT();
}