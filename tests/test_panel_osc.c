#include "panel_osc.h"
#undef NDEBUG
#include <assert.h>
#include <string.h>

int main(void)
{
    static const uint8_t first[] = "/screen/cue/1\0\0\0,\0\0";
    static const uint8_t last[] = "/screen/cue/32\0\0,f\0\0\x3f\x80\0";
    static const uint8_t release[] = "/screen/cue/1\0\0\0,i\0\0\0\0\0";
    static const uint8_t too_high[] = "/screen/cue/33\0\0,\0\0";
    static const uint8_t leading_zero[] = "/screen/cue/01\0\0,\0\0";
    static const uint8_t wildcard[] = "/screen/cue/*\0\0\0,\0\0";
    static const uint8_t common_first[] = "/pixlite/cue/1\0\0,\0\0";
    static const uint8_t common_last[] = "/pixlite/cue/32\0,\0\0";
    static const uint8_t common_unmapped[] = "/pixlite/cue/33\0,\0\0";
    assert(panel_osc_cue_number(first, sizeof(first)) == 1);
    assert(panel_osc_cue_number(last, sizeof(last)) == 32);
    assert(panel_osc_cue_number(common_first, sizeof(common_first)) == 1);
    assert(panel_osc_cue_number(common_last, sizeof(common_last)) == 32);
    assert(!panel_osc_cue_number(common_unmapped, sizeof(common_unmapped)));
    assert(!panel_osc_cue_number(release, sizeof(release)));
    assert(!panel_osc_cue_number(too_high, sizeof(too_high)));
    assert(!panel_osc_cue_number(leading_zero, sizeof(leading_zero)));
    assert(!panel_osc_cue_number(wildcard, sizeof(wildcard)));
    assert(!panel_osc_cue_number(first, sizeof(first) - 1));
    uint8_t corrupt[sizeof(first)];
    memcpy(corrupt, first, sizeof(first));
    corrupt[15] = 1;
    assert(!panel_osc_cue_number(corrupt, sizeof(corrupt)));

    static panel_profile_t profile = {.page_count = 2, .pages = {
        {.cue_count = 1, .cues = {{.id = "cue-one", .visible = 1}}},
        {.cue_count = 1, .cues = {{.id = "cue-two", .visible = 1}}},
    }};
    size_t page, slot;
    assert(panel_osc_find_cue(&profile, "cue-one", &page, &slot) && page == 0 && slot == 0);
    profile_cue_t original = profile.pages[0].cues[0];
    profile.pages[0].cues[0] = profile.pages[1].cues[0];
    profile.pages[1].cues[0] = original;
    assert(panel_osc_find_cue(&profile, "cue-one", &page, &slot) && page == 1 && slot == 0);
    profile.pages[1].cues[0].visible = 0;
    assert(!panel_osc_find_cue(&profile, "cue-one", &page, &slot));
    profile.pages[1].cue_count = 0;
    assert(!panel_osc_find_cue(&profile, "cue-one", &page, &slot));
    return 0;
}
