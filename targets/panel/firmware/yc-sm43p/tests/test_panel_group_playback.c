#include <assert.h>
#include "../main/panel_group_playback.h"

static bool authorized(void *context) { return *(bool *)context; }

int main(void)
{
    assert(panel_group_available(0x8005, 1, 4) == 0x8000);
    assert(panel_group_available(0x8005, 5, 0x8000) == 0);
    assert(panel_group_available(0xffff, 1, 0) == 0xfffe);
    assert(panel_group_available(0x0005, 0x0002, 0) == 5);
    bool allowed = true;
    // The approved action was for the first controller. Its payload must
    // never leak into another member's independently captured selection.
    pixlite_play_request_t approved = {.action = PIXLITE_ACTION_FILE, .file = "Other.pl",
        .authorized = authorized, .context = &allowed, .intensity_percent = 55, .colour = {.rgb_level = 8}};
    panel_group_member_t member = {.controller = {.mac = "02ABCDEF0001"},
        .binding = {.mac = "02ABCDEF0001", .file = "Lobby.scn", .mode = PROFILE_CUE_FILE_LOOP}};
    pixlite_play_request_t request;
    assert(panel_member_request(&member, &approved, NULL, &request));
    assert(request.action == PIXLITE_ACTION_FILE && request.loop && request.file == member.binding.file);
    assert(!request.intensity_percent && !request.colour.rgb_level);
    assert(!strcmp(panel_member_action(&member), "Loop until stopped"));
    assert(request.authorized(request.context));
    allowed = false;
    assert(!request.authorized(request.context));
    member.binding.mode = PROFILE_CUE_FILE_ONCE;
    assert(panel_member_request(&member, &approved, NULL, &request) && !request.loop);
    member.binding.mac[11] = '2';
    assert(!panel_member_request(&member, &approved, NULL, &request));
    member.binding.mac[11] = '1';
    strcpy(member.binding.file, "wrong.txt");
    assert(!panel_member_request(&member, &approved, NULL, &request));
    member.binding.mode = PROFILE_CUE_LIVE;
    assert(!panel_member_request(&member, &approved, NULL, &request));
    approved.action = PIXLITE_ACTION_LIVE;
    assert(!panel_member_request(&member, &approved, NULL, &request));
    member.binding.file[0] = 0;
    assert(panel_member_request(&member, &approved, NULL, &request));
    assert(request.action == PIXLITE_ACTION_LIVE && !request.file && !request.loop);
    member.binding.mode = PROFILE_CUE_BLANK;
    assert(!panel_member_request(&member, &approved, NULL, &request));
    approved.action = PIXLITE_ACTION_BLANK;
    assert(panel_member_request(&member, &approved, NULL, &request) && request.action == PIXLITE_ACTION_BLANK);
    member.binding.mode = PROFILE_CUE_COLOUR;
    approved.action = PIXLITE_ACTION_COLOUR;
    pixlite_colour_selection_t colour = {.rgb_level = 50};
    assert(!panel_member_request(&member, &approved, NULL, &request));
    assert(panel_member_request(&member, &approved, &colour, &request));
    assert(!request.file && request.colour.rgb_level == 50 && request.action == PIXLITE_ACTION_COLOUR);
    member.binding.mode = 255;
    assert(!panel_member_action(&member) && !panel_member_request(&member, &approved, NULL, &request));
    return 0;
}
