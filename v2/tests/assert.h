/* assert.h —— 极简测试宏（自己写的，不引第三方） */
#ifndef V2_TEST_ASSERT_H
#define V2_TEST_ASSERT_H

#include <stdio.h>

static int g_tests_run = 0;
static int g_tests_failed = 0;

#define TEST_BEGIN(name) \
    do { (void)printf("== %s ==\n", (name)); } while (0)

#define TEST_END() \
    do { \
        (void)printf("-- %d 项，失败 %d 项\n", g_tests_run, g_tests_failed); \
        return (g_tests_failed == 0) ? 0 : 1; \
    } while (0)

#define CHECK(cond) \
    do { \
        g_tests_run++; \
        if (!(cond)) { \
            g_tests_failed++; \
            (void)fprintf(stderr, "  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
        } \
    } while (0)

#endif /* V2_TEST_ASSERT_H */
