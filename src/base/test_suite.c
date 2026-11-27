internal inline b8
dot_test_suites_print()
{
    dot_print("Total suites: %" PRIu64 "\n", LINKER_SECTION_COUNT(DOT_Test));
    b8 succeeded = true;
    for EACH_LINKER_SECTION_ITEM(DOT_Test, test){
        SourceLocation location = SourceLocationGet(test->location);
        dot_print(" Suite name: %s at %S:%u\n", test->name, location.file, location.line);
    }
    return succeeded;
}

internal inline b8
dot_test_suites_run()
{
    dot_print("Running %" PRIu64 " Tests Suites\n", LINKER_SECTION_COUNT(DOT_Test));
    b8 succeeded = true;
    for EACH_LINKER_SECTION_ITEM(DOT_Test, test){
        DOT_TestResults res = test->test_fn();
        dot_print("Test '%s' Succeeded %u/%u\n\n", test->name, res.passed, res.total_tests);
        if(res.passed != res.total_tests){
            succeeded = false;
        }
    }
    return succeeded;
}
