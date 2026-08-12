/* ============================================================================
 *  MODULE 8: TESTING & VALIDATION MODULE
 *  File: test_framework.h
 *
 *  A tiny, header-only test framework with zero external dependencies
 *  (no CUnit / no third-party library required). Keeping the whole
 *  project buildable with nothing but gcc + pthread makes it far easier
 *  to compile and demonstrate on any Linux machine, including during a
 *  live presentation where installing extra packages may not be
 *  possible.
 *
 *  Usage pattern (see tests/test_unit.c and tests/test_integration.c):
 *
 *      #include "test_framework.h"
 *
 *      static void test_something(void) {
 *          TF_ASSERT_TRUE(1 == 1);
 *          TF_ASSERT_STREQ("a", "a");
 *      }
 *
 *      int main(void) {
 *          TF_BEGIN("Suite name");
 *          TF_RUN(test_something);
 *          return TF_END();
 *      }
 * ==========================================================================*/

#ifndef TEST_FRAMEWORK_H
#define TEST_FRAMEWORK_H

#include <stdio.h>
#include <string.h>

static int tf_checks_run    = 0;
static int tf_checks_failed = 0;

#define TF_BEGIN(suite_name) \
    printf("\n===================== %s =====================\n", (suite_name))

#define TF_RUN(test_fn) \
    do { printf("\n -- %s --\n", #test_fn); test_fn(); } while (0)

#define TF_CHECK(cond, desc) \
    do { \
        tf_checks_run++; \
        if (cond) { \
            printf("  [PASS] %s\n", (desc)); \
        } else { \
            printf("  [FAIL] %s  (%s:%d)\n", (desc), __FILE__, __LINE__); \
            tf_checks_failed++; \
        } \
    } while (0)

#define TF_ASSERT_TRUE(cond)        TF_CHECK((cond), #cond)
#define TF_ASSERT_FALSE(cond)       TF_CHECK(!(cond), "!(" #cond ")")
#define TF_ASSERT_EQ(actual, expected)   TF_CHECK((actual) == (expected), #actual " == " #expected)
#define TF_ASSERT_NULL(ptr)         TF_CHECK((ptr) == NULL, #ptr " == NULL")
#define TF_ASSERT_NOT_NULL(ptr)     TF_CHECK((ptr) != NULL, #ptr " != NULL")
#define TF_ASSERT_STREQ(a, b)       TF_CHECK(strcmp((a), (b)) == 0, #a " equals " #b)

/* Call once at the end of main(). Prints a PASS/FAIL summary line and
 * returns a process exit code (0 == all checks passed, 1 == 1+ failed),
 * so the Makefile / shell scripts can detect failures the normal way.   */
static int tf_summary(void) {
    printf("\n------------------------------------------------------------\n");
    printf(" RESULT: %d/%d checks passed", tf_checks_run - tf_checks_failed, tf_checks_run);
    if (tf_checks_failed == 0) {
        printf("  -> ALL TESTS PASSED\n");
    } else {
        printf("  -> %d CHECK(S) FAILED\n", tf_checks_failed);
    }
    printf("==============================================================\n");
    return (tf_checks_failed == 0) ? 0 : 1;
}
#define TF_END() tf_summary()

#endif /* TEST_FRAMEWORK_H */
