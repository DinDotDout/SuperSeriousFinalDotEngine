#ifndef BASE_TESTS_H
#define BASE_TESTS_H

#ifndef DOT_TESTS
#   define DOT_TESTS DOT_DEBUG
#endif

typedef struct DOT_TestResults
{
    u32 total_tests;
    u32 passed;
}DOT_TestResults;

typedef struct alignas(16) DOT_Test
{
    u32 test_fn_count;
    DOT_TestResults (*test_fn)(void);

    char   *name;
    SourceLocationField(location)
}DOT_Test;

LINKER_SECTION_DECLARE(DOT_Test);

#define DOT_TEST_CHECK(test, name, expr) \
do{ \
    test.total_tests++; \
    String8 status = str8_lit("Failed"); \
    if (expr) { \
        status = str8("Passed"); \
        test.passed++; \
    } \
    log_report("\tUNIT TEST '{}' {}: {} {} {}\n", fmt_cstr(name), fmt_str8(status), fmt_cstr(__FILE__), fmt_int(__LINE__), fmt_cstr(#expr)); \
}while(0)

#define DOT_MERGE_TEST_RESULTS(into, from) \
do{ \
    DOT_TestResults _temp = (from); \
    (into).total_tests += _temp.total_tests; \
    (into).passed      += _temp.passed; \
}while(0)

#if DOT_TESTS
#   define DOT_TEST_SUITE(fn) \
       internal inline DOT_TestResults fn(void); \
       LINKER_SECTION_ITEM(DOT_Test) const dot_g_test_##fn = { \
           .name = #fn, \
           .test_fn = fn, \
           SourceLocationInit(location) \
       }; \
       internal inline DOT_TestResults fn()
#else
#   define DOT_TEST_SUITE(fn) internal inline DOT_TestResults fn(void)
#endif

internal inline b8      dot_test_suites_print();
internal inline b8      dot_test_suites_run();

#endif // !BASE_TESTS_H 
