#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "cJSON.h"
#include "pixlite_wire.h"

static void test_power(void)
{
    const char *models[] = {"PixLite A4-S Mk3", "PixLite A16-S Mk3", "PixLite E16-S Mk3", "Unknown"};
    pixlite_power_capability_t capability;
    char identity[512];
    for (unsigned i = 0; i < 4; ++i) {
        snprintf(identity, sizeof(identity), "{\"resp\":\"constantRead\",\"id\":1,\"result\":{\"constant\":{\"dev\":"
            "{\"prodFamily\":1349089331,\"macAddr\":\"02-AB-CD-EF-00-01\",\"prodName\":\"%s\","
            "\"pixPorts\":%u,\"pwrOut\":true,\"pwrBanksIn\":2,\"pwrPixVolts\":true}}}}",
            models[i], i == 0 ? 4 : 16);
        assert(pixlite_decode_power_identity(identity, strlen(identity), 1, "02ABCDEF0001", &capability));
        assert(capability.ports == (i < 2 ? (i == 0 ? 4 : 16) : 0));
        assert(!pixlite_decode_power_identity(identity, strlen(identity), 2, "02ABCDEF0001", &capability));
        assert(!capability.ports);
        assert(!pixlite_decode_power_identity(identity, strlen(identity), 1, "02ABCDEF0002", &capability));
    }
    const char *invalid_caps[] = {
        "\"pixPorts\":16,\"pwrOut\":true,\"pwrBanksIn\":1",
        "\"pixPorts\":4,\"pwrOut\":\"true\",\"pwrBanksIn\":1",
        "\"pixPorts\":4,\"pwrOut\":1,\"pwrBanksIn\":1",
        "\"pixPorts\":4,\"pwrOut\":true,\"pwrOut\":true,\"pwrBanksIn\":1",
        "\"pixPorts\":4,\"pwrOut\":false,\"pwrBanksIn\":1",
        "\"pixPorts\":4,\"pwrOut\":true,\"pwrBanksIn\":3",
        "\"pixPorts\":4,\"pwrOut\":true,\"pwrBanksIn\":-1",
        "\"pixPorts\":4,\"pwrOut\":true,\"pwrBanksIn\":null",
    };
    for (unsigned i = 0; i < sizeof(invalid_caps) / sizeof(*invalid_caps); ++i) {
        snprintf(identity, sizeof(identity), "{\"resp\":\"constantRead\",\"id\":1,\"result\":{\"constant\":{\"dev\":"
            "{\"prodFamily\":1349089331,\"macAddr\":\"02-AB-CD-EF-00-01\",\"prodName\":\"PixLite A4-S Mk3\",%s}}}}", invalid_caps[i]);
        assert(pixlite_decode_power_identity(identity, strlen(identity), 1, "02ABCDEF0001", &capability));
        assert(!capability.ports);
    }
    capability = (pixlite_power_capability_t){.ports = 4, .banks = 2, .electronic_fuse = true, .port_voltage = true};
    const char sample[] = "{\"resp\":\"statisticRead\",\"id\":7,\"result\":{\"statistic\":{\"dev\":{\"bankVolt\":[0,null]},"
        "\"pixPwrOuts\":{\"current\":[0,null,-1,1.5],\"voltage\":[65535,65536,\"12000\",false],"
        "\"stat\":[\"Good\",\"OvrCur\",\"Inactv\",\"Future\"],\"fuseGood\":[true,true,true,true]}}}}";
    pixlite_power_t power;
    assert(pixlite_decode_power(sample, strlen(sample), 7, &capability, &power));
    assert(power.bank_mv[0].known && !power.bank_mv[0].value && !power.bank_mv[1].known);
    assert(power.ports[0].current_ma.known && !power.ports[0].current_ma.value);
    assert(!power.ports[1].current_ma.known && !power.ports[2].current_ma.known && !power.ports[3].current_ma.known);
    assert(power.ports[0].voltage_mv.known && power.ports[0].voltage_mv.value == 65535);
    assert(!power.ports[1].voltage_mv.known && !power.ports[2].voltage_mv.known && !power.ports[3].voltage_mv.known);
    assert(power.ports[1].fuse == PIXLITE_FUSE_OVERCURRENT && power.ports[2].fuse == PIXLITE_FUSE_NO_BANK_POWER);
    assert(power.ports[3].fuse == PIXLITE_FUSE_UNKNOWN);
    assert(!pixlite_decode_power(sample, strlen(sample), 8, &capability, &power));
    const char *invalid_states[] = {
        "\"stat\":[\"Good\"],\"current\":[10],\"voltage\":[20]",
        "\"stat\":false",
        "\"stat\":[null,null,null,null]",
        "\"stat\":[\"Future\",\"Future\",\"Future\",\"Future\"]",
        "\"stat\":null,\"stat\":null",
    };
    char reply[512];
    for (unsigned i = 0; i < sizeof(invalid_states) / sizeof(*invalid_states); ++i) {
        snprintf(reply, sizeof(reply), "{\"resp\":\"statisticRead\",\"id\":7,\"result\":{\"statistic\":{"
            "\"pixPwrOuts\":{\"fuseGood\":[true,true,true,true],%s}}}}", invalid_states[i]);
        assert(pixlite_decode_power(reply, strlen(reply), 7, &capability, &power));
        for (unsigned j = 0; j < 4; ++j) {
            assert(power.ports[j].fuse == PIXLITE_FUSE_UNKNOWN && !power.ports[j].current_ma.known && !power.ports[j].voltage_mv.known);
        }
    }
    const char legacy[] = "{\"resp\":\"statisticRead\",\"id\":7,\"result\":{\"statistic\":{"
        "\"pixPwrOuts\":{\"fuseGood\":[true,false,null,1]}}}}";
    capability.electronic_fuse = false;
    capability.port_voltage = false;
    assert(pixlite_decode_power(legacy, strlen(legacy), 7, &capability, &power));
    assert(power.ports[0].fuse == PIXLITE_FUSE_ACTIVE && power.ports[1].fuse == PIXLITE_FUSE_BLOWN);
    assert(power.ports[2].fuse == PIXLITE_FUSE_UNKNOWN && power.ports[3].fuse == PIXLITE_FUSE_UNKNOWN);
    const char error[] = "{\"resp\":\"statisticRead\",\"id\":7,\"err\":{\"code\":1},\"result\":{\"statistic\":{}}}";
    assert(!pixlite_decode_power(error, strlen(error), 7, &capability, &power));
}

int main(void)
{
    test_power();
    const char version[] = "{\"resp\":\"version\",\"result\":{\"prodFamily\":1349089331,"
        "\"apiVer\":[{\"maj\":\"v2\",\"min\":[1,2]},{\"maj\":\"v1\",\"min\":[2,12]}],"
        "\"operUser\":{\"en\":true,\"authReqd\":true}}}";
    pixlite_version_t result = {0};
    assert(pixlite_decode_version(version, strlen(version), &result));
    assert(result.minor == 9 && result.operator_info_available && result.operator_enabled && result.operator_auth_required);
    const char old[] = "{\"resp\":\"version\",\"result\":{\"prodFamily\":1349089331,"
        "\"apiVer\":[{\"maj\":\"v1\",\"min\":[0,3]}]}} \r\n";
    assert(pixlite_decode_version(old, strlen(old), &result) && result.minor == 3 && !result.operator_info_available);
    const char *invalid[] = {
        "{\"resp\":\"version\",\"err\":\"Forbidden\"}",
        "{\"resp\":\"version\",\"result\":{\"prodFamily\":1,\"apiVer\":[{\"maj\":\"v1\",\"min\":[0,9]}]}}",
        "{\"resp\":\"version\",\"result\":{\"prodFamily\":1349089331,\"apiVer\":[{\"maj\":\"v1\",\"min\":[10,15]}]}}",
        "{\"resp\":\"version\",\"result\":{\"prodFamily\":1349089331,\"apiVer\":[{\"maj\":\"v1\",\"min\":[8,7]}]}}",
        "{\"resp\":\"version\",\"result\":{\"prodFamily\":1349089331,\"apiVer\":[{\"maj\":\"v1\",\"min\":[0,3.5]}]}}",
        "{\"resp\":\"version\",\"result\":{\"prodFamily\":1349089331,\"apiVer\":[{\"maj\":\"v1\",\"min\":[0,9]},{\"maj\":\"v1\",\"min\":[0,5]}]}}",
        "{\"resp\":\"version\",\"result\":{\"prodFamily\":1349089331,\"apiVer\":[{\"maj\":\"v1\",\"min\":[0,9]}],\"operUser\":{\"en\":1,\"authReqd\":false}}}",
        "{\"resp\":\"version\",\"resp\":\"version\",\"result\":{\"prodFamily\":1349089331,\"apiVer\":[{\"maj\":\"v1\",\"min\":[0,9]}]}}",
        "{\"resp\":\"version\\u0000\",\"result\":{\"prodFamily\":1349089331,\"apiVer\":[{\"maj\":\"v1\",\"min\":[0,9]}]}}",
        "{\"resp\":\"version\",\"result\":{\"prodFamily\":1349089331,\"apiVer\":[{\"maj\":\"v1\",\"min\":[0,9]}]}} []",
    };
    for (size_t i = 0; i < sizeof(invalid) / sizeof(*invalid); ++i) {
        assert(!pixlite_decode_version(invalid[i], strlen(invalid[i]), &result));
        assert(result.minor == 3);
    }

    const char identity[] = "{\"resp\":\"constantRead\",\"id\":1,\"result\":{\"constant\":{\"dev\":"
        "{\"macAddr\":\"02-ab-cd-ef-00-01\",\"prodFamily\":1349089331}}}}";
    assert(pixlite_identity_matches(identity, strlen(identity), 1, "02ABCDEF0001"));
    assert(!pixlite_identity_matches(identity, strlen(identity), 2, "02ABCDEF0001"));
    assert(!pixlite_identity_matches(identity, strlen(identity), 1, "02ABCDEF0002"));
    assert(!pixlite_identity_matches(identity, strlen(identity) - 1, 1, "02ABCDEF0001"));
    assert(!pixlite_identity_matches(identity, strlen(identity), 1, "02-ABCDEF0001"));
    const char compact[] = "{\"resp\":\"constantRead\",\"id\":1,\"result\":{\"constant\":{\"dev\":"
        "{\"macAddr\":\"02abcdEF0001\",\"prodFamily\":1349089331}}}}";
    assert(pixlite_identity_matches(compact, strlen(compact), 1, "02ABCDEF0001"));
    assert(!pixlite_identity_matches(compact, strlen(compact), 1, "02ABCDEF0002"));
    const char mixed[] = "{\"resp\":\"constantRead\",\"id\":1,\"result\":{\"constant\":{\"dev\":"
        "{\"macAddr\":\"02-ab-cd:ef-00-01\",\"prodFamily\":1349089331}}}}";
    assert(!pixlite_identity_matches(mixed, strlen(mixed), 1, "02ABCDEF0001"));

    const char duplicate[] = "{\"resp\":\"constantRead\",\"id\":1,\"result\":{\"constant\":{\"dev\":"
        "{\"macAddr\":\"02-ab-cd-ef-00-01\",\"macAddr\":\"02-ab-cd-ef-00-01\",\"prodFamily\":1349089331}}}}";
    assert(!pixlite_identity_matches(duplicate, strlen(duplicate), 1, "02ABCDEF0001"));

    cJSON *files = NULL;
    const char empty[] = "{\"resp\":\"fileList\",\"id\":2,\"result\":{\"files\":[]}}";
    assert(pixlite_decode_catalogue(empty, strlen(empty), 2, &files) == PIXLITE_CATALOGUE_COMPLETE);
    assert(cJSON_IsArray(files) && cJSON_GetArraySize(files) == 0);
    cJSON_Delete(files);
    const char bad_file[] = "{\"resp\":\"fileList\",\"id\":2,\"result\":{\"files\":["
        "{\"file\":\"Good.scn\",\"attr\":\"v\",\"size\":0},{\"file\":\"../Bad.pl\",\"attr\":\"v\",\"size\":1}]}}";
    assert(pixlite_decode_catalogue(bad_file, strlen(bad_file), 2, &files) == PIXLITE_CATALOGUE_UNAVAILABLE && !files);
    const char hidden[] = "{\"resp\":\"fileList\",\"id\":2,\"result\":{\"files\":["
        "{\"file\":\"Late.pl\",\"attr\":\"h\",\"size\":1024}]}}";
    assert(pixlite_decode_catalogue(hidden, strlen(hidden), 2, &files) == PIXLITE_CATALOGUE_COMPLETE);
    const cJSON *entry = cJSON_GetArrayItem(files, 0);
    assert(cJSON_IsFalse(cJSON_GetObjectItemCaseSensitive(entry, "visible")));
    assert(strcmp(cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(entry, "name")), "Late.pl") == 0);
    cJSON_Delete(files);
    assert(pixlite_decode_catalogue(hidden, strlen(hidden), 3, &files) == PIXLITE_CATALOGUE_UNAVAILABLE && !files);
    assert(pixlite_decode_catalogue(hidden, strlen(hidden) - 3, 2, &files) == PIXLITE_CATALOGUE_UNAVAILABLE && !files);
    char catalogue[8192] = "{\"resp\":\"fileList\",\"id\":2,\"result\":{\"files\":[";
    size_t pos = strlen(catalogue);
    for (unsigned i = 0; i <= PIXLITE_MAX_MEDIA; ++i) {
        pos += snprintf(catalogue + pos, sizeof(catalogue) - pos,
            "%s{\"file\":\"Scene-%u.scn\",\"attr\":\"v\",\"size\":0}", i ? "," : "", i);
    }
    strcpy(catalogue + pos, "]}}");
    assert(pixlite_decode_catalogue(catalogue, strlen(catalogue), 2, &files) == PIXLITE_CATALOGUE_LIMIT && !files);

    pixlite_status_t status = {0};
    const char playback[] = "{\"resp\":\"statusRead\",\"id\":3,\"result\":{\"status\":{\"mode\":\"playback\","
        "\"params\":{\"op\":\"File\",\"file\":\"Show.pl\",\"cnt\":0},"
        "\"state\":{\"op\":\"File\",\"file\":\"Intro.scn\",\"paus\":true,\"err\":{\"code\":17,\"msg\":\"File read error\"}}}}}";
    assert(pixlite_decode_status(playback, strlen(playback), 3, &status));
    assert(strcmp(status.mode, "playback") == 0 && strcmp(status.operation, "File") == 0);
    assert(strcmp(status.file, "Show.pl") == 0 && strcmp(status.playlist_item, "Intro.scn") == 0);
    assert(status.has_pause && status.paused && status.has_error && status.error_code == 17);
    assert(status.has_count && status.count == 0);
    assert(!pixlite_decode_status(playback, strlen(playback), 2, &status) && status.has_error);
    assert(!pixlite_decode_status(playback, strlen(playback) - 1, 3, &status));
    const char live[] = "{\"resp\":\"statusRead\",\"id\":3,\"result\":{\"status\":{\"mode\":\"live\"}}}";
    assert(pixlite_decode_status(live, strlen(live), 3, &status));
    assert(strcmp(status.mode, "live") == 0 && !status.operation && !status.has_pause && !status.has_error);
    const char bad_status[] = "{\"resp\":\"statusRead\",\"id\":3,\"result\":{\"status\":{\"mode\":\"playback\","
        "\"params\":{\"op\":\"File\",\"file\":\"Show.pl\",\"cnt\":0},\"state\":{\"paus\":0}}}}";
    assert(!pixlite_decode_status(bad_status, strlen(bad_status), 3, &status));
    assert(strcmp(status.mode, "live") == 0);

    char body[256];
    const char name[] = "Soir\xc3\xa9" "e A.scn";
    const size_t size = pixlite_file_request(17, name, false, body, sizeof(body));
    assert(size > 0 && size == strlen(body));
    const char prefix[] = "{\"req\":\"modePlayback\",\"id\":17,\"params\":";
    assert(strncmp(body, prefix, sizeof(prefix) - 1) == 0);
    cJSON *json = cJSON_Parse(body);
    const cJSON *params = cJSON_GetObjectItemCaseSensitive(json, "params");
    assert(strcmp(cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json, "req")), "modePlayback") == 0);
    assert(cJSON_GetObjectItemCaseSensitive(json, "id")->valueint == 17);
    assert(strcmp(cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(params, "file")), name) == 0);
    assert(cJSON_GetObjectItemCaseSensitive(params, "cnt")->valueint == 1);
    cJSON_Delete(json);
    assert(pixlite_file_request(18, "Evening.pl", true, body, sizeof(body)) && strstr(body, "\"cnt\":0"));
    char longest[65];
    memset(longest, 'a', 59);
    strcpy(longest + 59, ".scn");
    assert(pixlite_file_request(19, longest, false, body, sizeof(body)));
    longest[59] = 'b';
    strcpy(longest + 60, ".scn");
    assert(!pixlite_file_request(19, longest, false, body, sizeof(body)));
    assert(!pixlite_file_request(19, "../outside.scn", false, body, sizeof(body)));
    assert(!pixlite_file_request(19, "*.scn", false, body, sizeof(body)));
    assert(!pixlite_file_request(19, "\xed\xa0\x80.scn", false, body, sizeof(body)));
    assert(!pixlite_file_request(19, "A\"B.scn", false, body, sizeof(body)));
    assert(!pixlite_file_request(19, "Evening.pl", false, body, 12));
    assert(!pixlite_file_request(0, "Evening.pl", false, body, sizeof(body)));
    const char accepted[] = "{\"resp\":\"modePlayback\",\"id\":17,\"result\":{\"status\":{\"mode\":\"playback\"}}}";
    const char refused[] = "{\"resp\":\"modePlayback\",\"id\":17,\"err\":{\"code\":3,\"msg\":\"File unavailable\"}}";
    const char ambiguous[] = "{\"resp\":\"modePlayback\",\"id\":17,\"result\":{},\"err\":{\"code\":3,\"msg\":\"Invalid\"}}";
    assert(pixlite_mode_ack(accepted, strlen(accepted), 17, "modePlayback", NULL) == PIXLITE_ACK_ACCEPTED);
    assert(pixlite_mode_ack(accepted, strlen(accepted), 17, "modeLive", NULL) == PIXLITE_ACK_UNKNOWN);
    assert(pixlite_mode_ack(accepted, strlen(accepted), 18, "modePlayback", NULL) == PIXLITE_ACK_UNKNOWN);
    assert(pixlite_mode_ack(accepted, strlen(accepted) - 2, 17, "modePlayback", NULL) == PIXLITE_ACK_UNKNOWN);
    uint16_t error_code = 0;
    assert(pixlite_mode_ack(refused, strlen(refused), 17, "modePlayback", &error_code) == PIXLITE_ACK_REJECTED);
    assert(error_code == 3);
    assert(pixlite_mode_ack(ambiguous, strlen(ambiguous), 17, "modePlayback", &error_code) == PIXLITE_ACK_UNKNOWN);
    assert(error_code == 0);
    const char statistics[] = "{\"resp\":\"statisticRead\",\"id\":6,\"result\":{\"statistic\":{"
        "\"net\":{\"ipAddr\":\"192.0.2.44\",\"netmask\":\"255.255.255.0\",\"gateway\":\"256.0.0.1\"},"
        "\"dev\":{\"temp\":{\"current\":-5.5},\"cpu\":0},"
        "\"eth\":{\"extp\":{\"linkUp\":[true,false,null,true],\"linkSpeed\":[1000,100,10,2500],"
        "\"linkFullDup\":[false,true,true,true]}}}}}";
    pixlite_statistics_t reading = {0};
    assert(pixlite_decode_statistics(statistics, strlen(statistics), 6, &reading));
    assert(strcmp(reading.address, "192.0.2.44") == 0 && strcmp(reading.netmask, "255.255.255.0") == 0);
    assert(!reading.gateway[0] && reading.has_temperature && reading.temperature == -5.5);
    assert(reading.has_cpu && reading.cpu == 0);
    assert(reading.port_count == 4 && reading.ports[0].link_up && reading.ports[0].speed == 1000);
    assert(reading.ports[0].has_duplex && !reading.ports[0].full_duplex);
    assert(reading.ports[1].has_link && !reading.ports[1].link_up && !reading.ports[1].speed && !reading.ports[1].has_duplex);
    assert(!reading.ports[2].has_link && !reading.ports[2].speed && !reading.ports[2].has_duplex);
    assert(reading.ports[3].link_up && !reading.ports[3].speed && reading.ports[3].full_duplex);
    assert(!pixlite_decode_statistics(statistics, strlen(statistics), 7, &reading));
    const char partial[] = "{\"resp\":\"statisticRead\",\"id\":6,\"result\":{\"statistic\":{"
        "\"net\":{\"ipAddr\":\"01.2.3.4\"},\"dev\":{\"temp\":{\"current\":null},\"cpu\":101},"
        "\"eth\":{\"extp\":{\"linkUp\":[true,true],\"linkSpeed\":[100],\"linkFullDup\":null}}}}}";
    assert(pixlite_decode_statistics(partial, strlen(partial), 6, &reading));
    assert(!reading.address[0] && !reading.has_temperature && !reading.has_cpu);
    assert(reading.port_count == 2 && reading.ports[0].link_up && !reading.ports[0].speed && !reading.ports[0].has_duplex);
    const char duplicate_output[] = "{\"resp\":\"statusRead\",\"id\":3,\"result\":{\"status\":{\"outInt\":["
        "{\"out\":\"Pix\",\"progPri\":\"Hi\",\"fc\":[255,96]},"
        "{\"out\":\"Pix\",\"progPri\":\"Lo\",\"fc\":[122,32]}]}}}";
    const char invalid_factor[] = "{\"resp\":\"statusRead\",\"id\":3,\"result\":{\"status\":{\"outInt\":["
        "{\"out\":\"Aux:1\",\"progPri\":\"Lo\",\"fc\":[122,256]}]}}}";
    pixlite_intensity_t intensity = {0};
    assert(!pixlite_decode_intensity(duplicate_output, strlen(duplicate_output), 3, &intensity));
    assert(!pixlite_decode_intensity(invalid_factor, strlen(invalid_factor), 3, &intensity));
    char output[128];
    assert(pixlite_intensity_request(4, 8, true, 0, output, sizeof(output)));
    assert(strcmp(output, "{\"req\":\"progInt\",\"id\":4,\"params\":{\"item\":[{\"out\":\"Aux:8\",\"op\":\"Lo\"}]}}") == 0);
    assert(pixlite_intensity_fade_request(5, 0, false, 20, 1500, output, sizeof(output)));
    assert(strcmp(output, "{\"req\":\"progInt\",\"id\":5,\"params\":{\"item\":[{\"out\":\"Pix\",\"op\":\"HiSet\",\"fc\":51,\"durMs\":1500}]}}") == 0);
    assert(!pixlite_intensity_request(4, 9, false, 50, output, sizeof(output)));
    assert(!pixlite_intensity_request(4, 0, false, 101, output, sizeof(output)));
    assert(!pixlite_intensity_request(4, 0, false, 50, output, 16));
    const char intensity_ack[] = "{\"resp\":\"progInt\",\"id\":4}";
    assert(pixlite_intensity_ack(intensity_ack, strlen(intensity_ack), 5) == PIXLITE_ACK_UNKNOWN);
    assert(pixlite_intensity_ack(intensity_ack, strlen(intensity_ack), 4) == PIXLITE_ACK_ACCEPTED);
    puts("PixLite version, playback, acknowledgement, statistics and intensity fixtures passed.");
}
