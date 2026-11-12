internal inline void
dot_test_suite_register(const DOT_Test *test)
{
    DOT_LOG("registering suite %s", test->name);
    ARRAY_PUSH(g_dot_test_suites, *test);
}

internal inline b8
dot_test_suites_print()
{
    dot_print("Total suites: %u\n", g_dot_test_suites.count);
    b8 succeeded = true;
    for(u32 i = 0; i < g_dot_test_suites.count; ++i){
        const DOT_Test *test = &ARRAY_GET(g_dot_test_suites, i);
        dot_print(" Suite name: %s at %s:%d\n", test->name, test->file, test->line);
    }
    return succeeded;
}

internal inline b8
dot_test_suites_run()
{
    dot_print("Running %u Tests Suites\n", g_dot_test_suites.count);
    b8 succeeded = true;
    for(u32 i = 0; i < g_dot_test_suites.count; ++i){
        const DOT_Test *test = &ARRAY_GET(g_dot_test_suites, i);
        DOT_TestResults res = test->test_fn();
        dot_print("Test '%s' Succeeded %u/%u\n\n", test->name, res.passed, res.total_tests);
        if(res.passed != res.total_tests){
            succeeded = false;
        }
    }
    return succeeded;
}
