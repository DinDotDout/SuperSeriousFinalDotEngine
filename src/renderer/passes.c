////////////////////////////////////////////////////////////////
/// RN_PASSES

// Kept sorted, a pass goes after the ones already registered with the same stage and priority
internal void
rn_pass_register(RN_PassList *list, RN_Pass const *pass)
{
    Assert(list->pass_count < RN_PASSES_MAX, "Too many passes ({})", fmt_int(RN_PASSES_MAX));
    i64 index = list->pass_count;
    for(;index > 0; --index){
        RN_Pass *previous = &list->passes[index - 1];

        b32 previous_runs_first = previous->stage < pass->stage
            || (previous->stage == pass->stage && previous->priority <= pass->priority);

        if(previous_runs_first){
            break;
        }
        list->passes[index] = *previous;
    }
    list->passes[index] = *pass;
    list->pass_count += 1;
}

internal void
rn_passes_record(RN_FrameRecordCtx *record, RN_PassList *list, RN_PassBlackboard *blackboard)
{
    for(i64 i = 0; i < list->pass_count; ++i){
        RN_Pass *pass = &list->passes[i];
        rn_gpu_profile_begin(record, pass->name, SourceLocation(), DOT_FUNC);
        pass->record(record, blackboard, pass->module);
        rn_gpu_profile_end(record);
    }
}
