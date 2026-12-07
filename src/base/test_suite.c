internal inline b8
dot_test_suites_print()
{
    log_report("Total suites: {}\n", fmt_uint(LINKER_SECTION_COUNT(DOT_Test)));
    b8 succeeded = true;
    for EACH_LINKER_SECTION_ITEM(DOT_Test, test){
        SourceLocation location = SourceLocationGet(test->location);
        log_report(" Suite name: {} at {}:{}\n", fmt_cstr(test->name), fmt_str8(location.file), fmt_uint(location.line));
    }
    return succeeded;
}

internal inline b8
dot_test_suites_run()
{
    log_report("Running {} Tests Suites\n", fmt_uint(LINKER_SECTION_COUNT(DOT_Test)));
    b8 succeeded = true;
    for EACH_LINKER_SECTION_ITEM(DOT_Test, test){
        DOT_TestResults res = test->test_fn();
        log_report("Test '{}' Succeeded {}/{}\n\n", fmt_cstr(test->name), fmt_uint(res.passed), fmt_uint(res.total_tests));
        if(res.passed != res.total_tests){
            succeeded = false;
        }
    }
    return succeeded;
}
