#ifndef BASE_TESTS_H
#define BASE_TESTS_H

typedef struct DOT_TestResults
{
    u32 total_tests;
    u32 passed;
}DOT_TestResults;

typedef struct alignas(16) DOT_Test
{
    u32 test_fn_count;
    DOT_TestResults (*test_fn)(void);

    char           *name;
    SourceLocation  location;
}DOT_Test;

LINKER_SECTION_DECLARE(DOT_Test);

typedef struct DOT_TestFailure DOT_TestFailure;
struct DOT_TestFailure
{
    DOT_TestFailure *next;
    const DOT_Test  *test;
    String8          check_name;
    String8          expression;
    SourceLocation   location;
};

typedef struct DOT_TestRun
{
    Arena *arena;
    b8     stdout_has_color;

    const DOT_Test  *current_test;
    DOT_TestResults *suite_results;

    DOT_TestFailure *first_failure;
    DOT_TestFailure *last_failure;
}DOT_TestRun;

#define DOT_TEST_CHECK(test, name, expr) \
do{ \
    b32            dot_test_check_passed     = (expr) ? true : false; \
    String8        dot_test_check_name       = str8(name); \
    String8        dot_test_check_expression = str8(#expr); \
    SourceLocation dot_test_check_location   = SourceLocation(); \
    dot_test_check_record(&(test), dot_test_check_passed, dot_test_check_name, dot_test_check_expression, dot_test_check_location); \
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
           .location = SourceLocationLit(), \
       }; \
       internal inline DOT_TestResults fn()
#else
#   define DOT_TEST_SUITE(fn) internal inline DOT_TestResults fn(void)
#endif

internal inline b8      dot_test_suites_print();
internal inline b8      dot_test_suites_run();
internal void           dot_test_check_record(DOT_TestResults *results, b32 passed, String8 check_name, String8 expression, SourceLocation location);

#endif // !BASE_TESTS_H 
