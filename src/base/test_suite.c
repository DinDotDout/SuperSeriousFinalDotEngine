global read_only String8 test_color_pass  = str8_lit("\x1b[32m");
global read_only String8 test_color_fail  = str8_lit("\x1b[31m");
global read_only String8 test_color_empty = str8_lit("\x1b[33m");
global read_only String8 test_color_dim   = str8_lit("\x1b[90m");
global read_only String8 test_color_bold  = str8_lit("\x1b[1m");
global read_only String8 test_color_reset = str8_lit("\x1b[0m");

global DOT_TestRun *g_test_run;

////////////////////////////////////////////////////////////////
/// TEST_REPORT

internal String8
test_color(String8 color)
{
    b32 has_color = g_test_run != NULL && g_test_run->stdout_has_color;
    String8 result = has_color ? color : str8();
    return(result);
}

internal String8
test_suite_status_color(DOT_TestResults results)
{
    String8 result = test_color_pass;
    if(results.total_tests == 0){
        result = test_color_empty;
    }else if(results.passed != results.total_tests){
        result = test_color_fail;
    }
    return(result);
}

internal String8
test_suite_status_name(DOT_TestResults results)
{
    String8 result = str8("PASS");
    if(results.total_tests == 0){
        result = str8("EMPTY");
    }else if(results.passed != results.total_tests){
        result = str8("FAIL");
    }
    return(result);
}

////////////////////////////////////////////////////////////////
/// TEST_SUITES

internal inline b8
dot_test_suites_print()
{
    log_report("Total suites: {}\n", fmt_uint(CountOfLinkerSectionItems(DOT_Test)));
    b8 succeeded = true;
    for EachLinkerSectionItem(DOT_Test, test){
        log_report(" Suite name: {} at {}:{}\n", fmt_cstr(test->name), fmt_str8(test->location.file), fmt_uint(test->location.line));
    }
    return succeeded;
}

internal void
dot_test_check_record(DOT_TestResults *results, b32 passed, String8 check_name, String8 expression, SourceLocation location)
{
    results->total_tests += 1;
    if(passed){
        results->passed += 1;
    }

    String8 status_color = passed ? test_color_pass : test_color_fail;
    String8 status_name  = passed ? str8("PASS") : str8("FAIL");
    String8 color        = test_color(status_color);
    String8 dim          = test_color(test_color_dim);
    String8 reset        = test_color(test_color_reset);
    log_report("    {}{}{} {} {}{}:{} {}{}\n",
        fmt_str8(color), fmt_str8(status_name), fmt_str8(reset),
        fmt_str8(check_name),
        fmt_str8(dim), fmt_str8(location.file), fmt_uint(location.line), fmt_str8(expression), fmt_str8(reset));

    b32 is_recording_failure = !passed && g_test_run != NULL;
    if(is_recording_failure){
        DOT_TestFailure *failure = push_struct(g_test_run->arena, DOT_TestFailure);
        failure->test       = g_test_run->current_test;
        failure->check_name = check_name;
        failure->expression = expression;
        failure->location   = location;
        SLL_QUEUE_PUSH(g_test_run->first_failure, g_test_run->last_failure, failure);
    }
}

internal void
test_run_summary_report(DOT_TestRun *run)
{
    String8 bold  = test_color(test_color_bold);
    String8 dim   = test_color(test_color_dim);
    String8 reset = test_color(test_color_reset);

    u64 suite_count        = CountOfLinkerSectionItems(DOT_Test);
    u64 suite_passed_count = 0;
    u64 check_count        = 0;
    u64 check_passed_count = 0;

    log_report("{}Test summary{}\n", fmt_str8(bold), fmt_str8(reset));
    u64 suite_index = 0;
    for EachLinkerSectionItem(DOT_Test, test){
        DOT_TestResults results      = run->suite_results[suite_index];
        String8         status_color = test_suite_status_color(results);
        String8         status_name  = test_suite_status_name(results);
        String8         color        = test_color(status_color);
        log_report("  {}{<5}{} {<24} {}/{}\n",
            fmt_str8(color), fmt_str8(status_name), fmt_str8(reset),
            fmt_cstr(test->name), fmt_uint(results.passed), fmt_uint(results.total_tests));

        if(results.passed == results.total_tests){
            suite_passed_count += 1;
        }
        check_count        += results.total_tests;
        check_passed_count += results.passed;
        suite_index        += 1;
    }

    if(run->first_failure != NULL){
        String8 fail_color = test_color(test_color_fail);
        log_report("\n{}Failed checks{}\n", fmt_str8(bold), fmt_str8(reset));
        for(DOT_TestFailure *failure = run->first_failure; failure != NULL; failure = failure->next){
            log_report("  {}FAIL{} {}: {} {}{}:{} {}{}\n",
                fmt_str8(fail_color), fmt_str8(reset),
                fmt_cstr(failure->test->name), fmt_str8(failure->check_name),
                fmt_str8(dim), fmt_str8(failure->location.file), fmt_uint(failure->location.line), fmt_str8(failure->expression), fmt_str8(reset));
        }
    }

    b32     all_passed    = check_passed_count == check_count;
    String8 overall_color = all_passed ? test_color_pass : test_color_fail;
    String8 color         = test_color(overall_color);
    log_report("\n{}Suites {}/{} passed, checks {}/{} passed{}\n",
        fmt_str8(color),
        fmt_uint(suite_passed_count), fmt_uint(suite_count),
        fmt_uint(check_passed_count), fmt_uint(check_count),
        fmt_str8(reset));
}

internal inline b8
dot_test_suites_run()
{
    u64 suite_count = CountOfLinkerSectionItems(DOT_Test);

    DOT_TestRun run      = {0};
    run.arena            = arena_create(.name = str8("Test Run Arena"));
    run.stdout_has_color = cast(b8)os_stdout_color_enable();
    run.suite_results    = push_array(run.arena, DOT_TestResults, suite_count);
    g_test_run           = &run;

    String8 bold  = test_color(test_color_bold);
    String8 reset = test_color(test_color_reset);
    log_report("Running {} test suites\n\n", fmt_uint(suite_count));

    b8  succeeded   = true;
    u64 suite_index = 0;
    for EachLinkerSectionItem(DOT_Test, test){
        run.current_test = test;
        log_report("{}{}{}\n", fmt_str8(bold), fmt_cstr(test->name), fmt_str8(reset));

        DOT_TestResults results = test->test_fn();
        run.suite_results[suite_index] = results;

        String8 status_color = test_suite_status_color(results);
        String8 color        = test_color(status_color);
        log_report("  {}{}/{} passed{}\n\n", fmt_str8(color), fmt_uint(results.passed), fmt_uint(results.total_tests), fmt_str8(reset));
        if(results.passed != results.total_tests){
            succeeded = false;
        }
        suite_index += 1;
    }

    test_run_summary_report(&run);

    g_test_run = NULL;
    arena_destroy(run.arena);
    return succeeded;
}
