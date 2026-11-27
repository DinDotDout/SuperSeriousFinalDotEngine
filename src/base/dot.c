#if DOT_OS_WINDOWS && DOT_DEBUG
internal void *
dot_section_padding_check_(void *begin, void *end, u64 item_size, char const *section_name)
{
    for(u8 *item = cast(u8*)begin; item < cast(u8*)end; item += item_size){
        b32 all_zero = true;
        for(u64 i = 0; i < item_size && all_zero; ++i){
            all_zero = item[i] == 0;
        }
        DOT_ASSERT(!all_zero, "Section %s has zero padding between its items, link with /INCREMENTAL:NO", section_name);
    }
    return(begin);
}
#endif
