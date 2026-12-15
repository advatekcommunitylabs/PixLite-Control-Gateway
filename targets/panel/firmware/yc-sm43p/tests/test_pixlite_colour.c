#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "pixlite_wire.h"

int main(void)
{
    char body[1024], output[256];
    pixlite_colour_selection_t selection = {.layout = {.pixel_type = "WS2811"}, .values = {1, 2, 3, 4, 5}};
    const char *types[] = {"RGB", "RGBW", "RGBWX"};
    for (unsigned count = 3; count <= 5; ++count) {
        snprintf(body, sizeof(body), "{\"resp\":\"configRead\",\"id\":8,\"result\":{\"saved\":false,\"config\":{\"pix\":{\"pixType\":\"WS2811\",\"colorType\":\"%s\"}}}}", types[count - 3]);
        pixlite_colour_layout_t layout = {0};
        assert(pixlite_decode_colour_layout(body, strlen(body), 8, &layout));
        assert(layout.channels == count && strcmp(layout.pixel_type, "WS2811") == 0);
        selection.layout = layout;
        for (unsigned i = 0; i < 5; ++i) selection.values[i] = i < count ? i + 1 : 0;
        assert(pixlite_valid_colour(&selection));
        const size_t bytes = pixlite_colour_request(4, &selection, output, sizeof(output));
        assert(bytes && bytes == strlen(output));
        cJSON *json = cJSON_Parse(output), *params = cJSON_GetObjectItemCaseSensitive(json, "params");
        assert(cJSON_GetArraySize(json) == 3 && cJSON_GetArraySize(params) == 5);
        const char *envelope[] = {"req", "id", "params"};
        const char *members[] = {"op", "color", "colorRes", "durMs", "fadeMs"};
        for (unsigned i = 0; i < 3; ++i) assert(!strcmp(cJSON_GetArrayItem(json, i)->string, envelope[i]));
        for (unsigned i = 0; i < 5; ++i) assert(!strcmp(cJSON_GetArrayItem(params, i)->string, members[i]));
        assert(strcmp(cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json, "req")), "modePlayback") == 0);
        assert(cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(json, "id")) == 4);
        assert(strcmp(cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(params, "op")), "Color") == 0);
        assert(strcmp(cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(params, "colorRes")), "8Bit") == 0);
        assert(cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(params, "durMs")) == 0 &&
            cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(params, "fadeMs")) == 0);
        const cJSON *values = cJSON_GetObjectItemCaseSensitive(params, "color");
        assert(cJSON_GetArraySize(values) == count);
        for (unsigned i = 0; i < count; ++i) assert(cJSON_GetNumberValue(cJSON_GetArrayItem(values, i)) == selection.values[i]);
        cJSON_Delete(json);
        assert(!pixlite_colour_request(4, &selection, output, 16));
        assert(!pixlite_colour_request(0, &selection, output, sizeof(output)));
    }
    const char *invalid_layouts[] = {
        "null", "{\"resp\":\"configRead\",\"id\":7,\"result\":{\"saved\":true,\"config\":{\"pix\":{\"pixType\":\"WS2811\",\"colorType\":\"RGB\"}}}}",
        "{\"resp\":\"configRead\",\"id\":8,\"result\":{\"saved\":1,\"config\":{\"pix\":{\"pixType\":\"WS2811\",\"colorType\":\"RGB\"}}}}",
        "{\"resp\":\"configRead\",\"id\":8,\"result\":{\"saved\":true,\"config\":{\"pix\":{\"pixType\":\"\",\"colorType\":\"RGB\"}}}}",
        "{\"resp\":\"configRead\",\"id\":8,\"result\":{\"saved\":true,\"config\":{\"pix\":{\"pixType\":\"Bad\\nType\",\"colorType\":\"RGB\"}}}}",
        "{\"resp\":\"configRead\",\"id\":8,\"result\":{\"saved\":true,\"config\":{\"pix\":{\"pixType\":\"WS2811\",\"colorType\":\"rgb\"}}}}",
        "{\"resp\":\"configRead\",\"id\":8,\"result\":{\"saved\":true,\"config\":{\"pix\":{\"pixType\":\"WS2811\",\"colorType\":\"RGB\",\"colorType\":\"RGBWX\"}}}}",
        "{\"resp\":\"configRead\",\"id\":8,\"err\":{},\"result\":{\"saved\":true,\"config\":{\"pix\":{\"pixType\":\"WS2811\",\"colorType\":\"RGB\"}}}}",
    };
    for (size_t i = 0; i < sizeof(invalid_layouts) / sizeof(*invalid_layouts); ++i) {
        pixlite_colour_layout_t untouched = {.channels = 99};
        assert(!pixlite_decode_colour_layout(invalid_layouts[i], strlen(invalid_layouts[i]), 8, &untouched));
        assert(untouched.channels == 99);
    }
    selection.values[0] = 256;
    assert(!pixlite_valid_colour(&selection));
    selection.values[0] = 1;
    selection.layout.channels = 3;
    assert(!pixlite_valid_colour(&selection)); /* Extra white channels may not be silently dropped. */
    selection.values[3] = selection.values[4] = 0;
    assert(pixlite_valid_colour(&selection));
    pixlite_colour_layout_t changed = selection.layout;
    strcpy(changed.pixel_type, "SK6812");
    assert(!pixlite_colour_layout_matches(&selection.layout, &changed));
    changed = selection.layout; changed.channels = 4;
    assert(!pixlite_colour_layout_matches(&selection.layout, &changed));

    const char *arrays[] = {"[1,2,3]", "[1,2,3,4]", "[1,2,3,4,5]"};
    for (unsigned count = 3; count <= 5; ++count) {
        selection.layout.channels = count;
        for (unsigned i = 0; i < 5; ++i) selection.values[i] = i < count ? i + 1 : 0;
        snprintf(body, sizeof(body), "{\"resp\":\"statusRead\",\"id\":5,\"result\":{\"status\":{\"mode\":\"playback\",\"params\":{\"op\":\"Color\",\"color\":%s,\"colorRes\":\"8Bit\"},\"state\":{\"cont\":true}}}}", arrays[count - 3]);
        pixlite_status_t status = {0};
        assert(pixlite_decode_status(body, strlen(body), 5, &status));
        assert(pixlite_status_matches_colour(&status, &selection));
        status.colour[count - 1]++;
        assert(!pixlite_status_matches_colour(&status, &selection));
        status.colour[count - 1]--;
        status.colour_16bit = true;
        assert(!pixlite_status_matches_colour(&status, &selection));
        status.colour_16bit = false; status.has_error = true;
        assert(!pixlite_status_matches_colour(&status, &selection));
    }
    const char *bad_arrays[] = {"[1,2]", "[1,2,3,4,5,6]", "[1,2,256]", "[1,2,-1]", "[1,2,3.5]", "[1,2,true]", "[1,2,null]", "null"};
    for (size_t i = 0; i < sizeof(bad_arrays) / sizeof(*bad_arrays); ++i) {
        snprintf(body, sizeof(body), "{\"resp\":\"statusRead\",\"id\":5,\"result\":{\"status\":{\"mode\":\"playback\",\"params\":{\"op\":\"Color\",\"color\":%s},\"state\":{\"cont\":true}}}}", bad_arrays[i]);
        pixlite_status_t status = {0};
        assert(!pixlite_decode_status(body, strlen(body), 5, &status));
    }

    for(unsigned bits=8;bits<=16;bits+=8) for(unsigned count=3;count<=5;++count) {
        const unsigned maximum=panel_colour_max(bits);
        selection=(pixlite_colour_selection_t){.layout={.pixel_type="RGB fixture",.channels=count},.colour_16bit=bits==16};
        const unsigned bases[]={maximum,maximum/3,maximum/7,maximum/5,maximum/9};
        for(unsigned i=0;i<count;++i)selection.values[i]=bases[i];
        for(unsigned step=0;step<=1024;++step) {
            unsigned level=(unsigned)((uint64_t)step*65535/1024);
            selection.rgb_level=panel_rgb_level_encode(level);
            assert(pixlite_colour_request(7,&selection,output,sizeof(output)));
            cJSON *doc=cJSON_Parse(output),*params=cJSON_GetObjectItemCaseSensitive(doc,"params");
            assert(!strcmp(cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(params,"colorRes")),bits==16?"16Bit":"8Bit"));
            const cJSON *values=cJSON_GetObjectItemCaseSensitive(params,"color");
            pixlite_status_t status={.mode="playback",.operation="Color",.has_colour=true,.has_continuous=true,.continuous=true,.colour_16bit=bits==16,.colour_count=count};
            for(unsigned i=0;i<count;++i) {
                unsigned expected=i<3?(unsigned)(((uint64_t)bases[i]*level+32767)/65535):bases[i];
                assert(cJSON_GetNumberValue(cJSON_GetArrayItem(values,i))==expected);
                status.colour[i]=expected;assert(selection.values[i]==bases[i]);
            }
            assert(pixlite_status_matches_colour(&status,&selection));
            status.colour[0]^=1;assert(!pixlite_status_matches_colour(&status,&selection));
            cJSON_Delete(doc);
        }
        selection.values[0]=maximum+1;assert(!pixlite_valid_colour(&selection));
        selection.values[0]=maximum;selection.rgb_level=65536;assert(!pixlite_valid_colour(&selection));
    }
    puts("Colour layout, bounded RGB/W/X commands and exact readback fixtures passed.");
}
