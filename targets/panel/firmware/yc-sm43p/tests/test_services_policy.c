#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../main/panel_services.h"
int main(void)
{
    panel_services_t settings, restored;
    panel_services_defaults(&settings);
    assert(settings.http && !settings.ntp_enabled && settings.revision==1);
    uint8_t record[PANEL_SERVICES_RECORD_BYTES];
    for(unsigned mode=0;mode<4;++mode){
        settings.http=(mode&1)!=0;settings.ntp_enabled=(mode&2)!=0;
        assert(panel_services_encode(&settings,record));assert(panel_services_decode(record,sizeof(record),&restored));
        assert(restored.http==settings.http&&restored.ntp_enabled==settings.ntp_enabled&&restored.revision==1&&!strcmp(restored.ntp_server,settings.ntp_server));
    }
    for(unsigned i=0;i<sizeof(record);++i){record[i]^=1;assert(!panel_services_decode(record,sizeof(record),&restored));record[i]^=1;}
    assert(!panel_services_decode(record,sizeof(record)-1,&restored));
    const char *invalid[]={"","-host","host-","host..name","host.","http://host","host:123","host/name","host\n"," host","école.local"};
    for(unsigned i=0;i<sizeof(invalid)/sizeof(invalid[0]);++i){strcpy(settings.ntp_server,invalid[i]);assert(!panel_services_valid(&settings));}
    memset(settings.ntp_server,'a',63);settings.ntp_server[63]=0;assert(panel_services_valid(&settings));
    settings.ntp_server[63]='a';assert(!panel_services_valid(&settings));
    panel_services_defaults(&settings);strcpy(settings.ntp_server,"192.0.2.123");assert(panel_services_valid(&settings));
    puts("Services policy: HTTP/on and NTP/off defaults, bounded DNS/IP input, four mode combinations and full record-corruption refusal passed.");
}
