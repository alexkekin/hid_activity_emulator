#ifndef UNITY_MIN_H
#define UNITY_MIN_H

// Minimal Unity-compatible harness for host builds.
//
// The PlatformIO `native` platform is unavailable on the development machine,
// so the suites are compiled directly by g++ inside WSL and this header stands
// in for Unity. It implements only the macros the suites use. On a machine
// where `pio test -e native` works, real Unity is used instead and this header
// is never included.

#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

void setUp(void);
void tearDown(void);

static int unity_tests_run = 0;
static int unity_failures = 0;
static const char* unity_current = "";
static jmp_buf unity_abort;

static inline void unity_fail(const char* file, int line, const char* message) {
    unity_failures++;
    printf("%s:%d:%s:FAIL: %s\n", file, line, unity_current, message);
    longjmp(unity_abort, 1);
}

static inline void unity_assert_eq_int(long long expected, long long actual,
                                const char* file, int line) {
    if (expected != actual) {
        char buf[128];
        snprintf(buf, sizeof(buf), "Expected %lld Was %lld", expected, actual);
        unity_fail(file, line, buf);
    }
}

static inline void unity_assert_eq_str(const char* expected, const char* actual,
                                const char* file, int line) {
    if (expected == NULL || actual == NULL || strcmp(expected, actual) != 0) {
        char buf[192];
        snprintf(buf, sizeof(buf), "Expected '%s' Was '%s'",
                 expected ? expected : "(null)", actual ? actual : "(null)");
        unity_fail(file, line, buf);
    }
}

#define UNITY_BEGIN() (unity_tests_run = 0, unity_failures = 0, 0)

#define UNITY_END()                                                          \
    (printf("-----------------------\n%d Tests %d Failures 0 Ignored\n%s\n",  \
            unity_tests_run, unity_failures, unity_failures ? "FAIL" : "OK"), \
     unity_failures)

#define RUN_TEST(fn)                              \
    do {                                          \
        unity_current = #fn;                      \
        unity_tests_run++;                        \
        setUp();                                  \
        if (setjmp(unity_abort) == 0) {            \
            fn();                                 \
            printf("%s:PASS\n", unity_current);   \
        }                                         \
        tearDown();                               \
    } while (0)

#define TEST_ASSERT_TRUE(condition)                                    \
    do {                                                               \
        if (!(condition)) {                                            \
            unity_fail(__FILE__, __LINE__, "Expected TRUE Was FALSE"); \
        }                                                              \
    } while (0)

#define TEST_ASSERT_FALSE(condition)                                   \
    do {                                                               \
        if ((condition)) {                                             \
            unity_fail(__FILE__, __LINE__, "Expected FALSE Was TRUE"); \
        }                                                              \
    } while (0)

#define TEST_ASSERT_EQUAL_UINT8(expected, actual)                  \
    unity_assert_eq_int((long long)(uint8_t)(expected),            \
                        (long long)(uint8_t)(actual), __FILE__, __LINE__)

#define TEST_ASSERT_EQUAL_UINT16(expected, actual)                 \
    unity_assert_eq_int((long long)(uint16_t)(expected),           \
                        (long long)(uint16_t)(actual), __FILE__, __LINE__)

#define TEST_ASSERT_EQUAL_UINT32(expected, actual)                 \
    unity_assert_eq_int((long long)(uint32_t)(expected),           \
                        (long long)(uint32_t)(actual), __FILE__, __LINE__)

#define TEST_ASSERT_EQUAL_INT8(expected, actual)                   \
    unity_assert_eq_int((long long)(int8_t)(expected),             \
                        (long long)(int8_t)(actual), __FILE__, __LINE__)

#define TEST_ASSERT_EQUAL_INT16(expected, actual)                  \
    unity_assert_eq_int((long long)(int16_t)(expected),            \
                        (long long)(int16_t)(actual), __FILE__, __LINE__)

#define TEST_ASSERT_EQUAL_CHAR(expected, actual)                   \
    unity_assert_eq_int((long long)(char)(expected),               \
                        (long long)(char)(actual), __FILE__, __LINE__)

#define TEST_ASSERT_EQUAL_STRING(expected, actual) \
    unity_assert_eq_str((expected), (actual), __FILE__, __LINE__)

#endif  // UNITY_MIN_H
