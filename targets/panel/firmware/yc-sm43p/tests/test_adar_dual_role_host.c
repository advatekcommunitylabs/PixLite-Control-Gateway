/* Shared held port table. No OS socket, multicast or controller traffic. */
#define main individual_responder_main
#include "test_adar_responder_host.c"
#undef main

static bool listener_open, client_open;
static unsigned scan_sends, scan_receives, client_closes, other_replies;
static bool reject_client_bind, reject_client_receive;
static uint16_t client_port;
static int dual_socket(int family,int type,int protocol)
{
    assert(listener_open&&!client_open&&family==AF_INET&&type==SOCK_DGRAM&&protocol==IPPROTO_UDP);
    client_open=true;return 6;
}
static int dual_bind(int fd,const struct sockaddr *address,socklen_t size)
{
    const struct sockaddr_in *local=(const struct sockaddr_in *)address;
    assert(fd==6&&client_open&&listener_open&&size==sizeof(*local));
    if(reject_client_bind||local->sin_port==host16(49151)){errno=EIO;return -1;}
    assert(!local->sin_port&&local->sin_addr.s_addr==INADDR_ANY);client_port=55000;return 0;
}
static int dual_close(int fd)
{assert(fd==6&&client_open&&listener_open);client_open=false;++client_closes;return 0;}
static int dual_option(int fd,int level,int option,const void *value,socklen_t size)
{assert(fd==6&&client_open&&listener_open);return held_option(5,level,option,value,size);}
static adar_panel_interface_t own_panel(void)
{
    adar_panel_interface_t panel={.address=0xc000020a,.netmask=0xffffff00,.version="92",.nickname="Panel",.web_ready=true};
    assert(esp_netif_get_mac(&interface,panel.mac)==ESP_OK);return panel;
}
static intptr_t dual_send(int fd,const void *bytes,size_t size,int flags,const struct sockaddr *address,socklen_t length)
{
    const struct sockaddr_in *destination=(const struct sockaddr_in *)address;
    assert(fd==6&&client_open&&listener_open&&!flags&&client_port!=49151);
    assert(length==sizeof(*destination)&&destination->sin_port==host16(49151));
    adar_request_t request;assert(adar_decode_request(bytes,size,&request));
    uint8_t response[ADAR_MAX_RESPONSE_BYTES];uint32_t reply_to;
    const adar_panel_interface_t panel=own_panel();
    /* Actual scanner request cannot cause the panel to discover itself. */
    assert(!adar_panel_reply(&allocation,&panel,0xeffffb01,bytes,size,response,sizeof(response),&reply_to));
    /* A different client's wildcard request is still answerable during scan. */
    request.excluded_count=0;uint8_t probe[ADAR_REQUEST_BYTES];
    const size_t probe_size=adar_encode_request(&request,probe,sizeof(probe));assert(probe_size);
    assert(adar_panel_reply(&allocation,&panel,0xeffffb01,probe,probe_size,response,sizeof(response),&reply_to));
    assert(reply_to==0xeffffb02);++other_replies;++scan_sends;scan_receives=0;
    return (intptr_t)size;
}
static intptr_t dual_receive(int fd,void *bytes,size_t capacity,int flags,struct sockaddr *address,socklen_t *size)
{
    assert(fd==6&&client_open&&listener_open&&!flags&&capacity==ADAR_MAX_RESPONSE_BYTES+1);
    assert(*size==sizeof(struct sockaddr_in));clock_us+=50000;
    if(reject_client_receive){errno=EIO;return -1;}
    if(scan_receives>=3){errno=EAGAIN;return -1;}
    const unsigned index=scan_receives++;
    const char *ip=index==0?"192.0.2.10":index==1?"192.0.2.44":"192.0.2.45";
    const char *mac=index==0?"02ABCDEF00FF":index==1?"02ABCDEF0001":"02ABCDEF0002";
    char body[180];snprintf(body,sizeof(body),"{\"prodFamily\":1349089331,\"ipAddr\":\"%s\",\"macAddr\":\"%s\",\"prodName\":\"PixLite Mk3\"}",ip,mac);
    struct sockaddr_in *sender=(struct sockaddr_in *)address;
    *sender=(struct sockaddr_in){.sin_family=AF_INET,.sin_port=host16(49151)};assert(parse_ip(AF_INET,ip,&sender->sin_addr));
    return adar_encode_response((const uint8_t *)body,strlen(body),bytes,capacity);
}
#undef socket
#undef bind
#undef close
#undef setsockopt
#undef sendto
#undef recvfrom
#define socket dual_socket
#define bind dual_bind
#define close dual_close
#define setsockopt dual_option
#define sendto dual_send
#define recvfrom dual_receive
#include "../main/adar_discovery.c"

int main(void)
{
    link=true;assert(parse_ip(AF_INET,"192.0.2.10",&info.ip));assert(parse_ip(AF_INET,"255.255.255.0",&info.netmask));
    const adar_panel_identity_t identity={.family=ADAR_PIXLITE_MK3_FAMILY,.a4s_compatibility=true};
    assert(adar_responder_start(&identity,true)==ESP_OK);
    assert(open_listener(&interface,&info)==5);listener_open=true;
    for(unsigned i=0;i<8;++i){
        cJSON *found=NULL;scan_sends=0;
        assert(adar_discover_pixlites(&found)==ESP_OK&&cJSON_GetArraySize(found)==2&&scan_sends==3);
        assert(listener_open&&!client_open&&client_closes==i+1);cJSON_Delete(found);
    }
    assert(other_replies==24);
    reject_client_bind=true;cJSON *found=(void *)1;
    assert(adar_discover_pixlites(&found)!=ESP_OK&&!found&&listener_open&&!client_open);
    reject_client_bind=false;reject_client_receive=true;
    assert(adar_discover_pixlites(&found)!=ESP_OK&&!found&&listener_open&&!client_open);
    held_close(5);listener_open=false;
    puts("ADAR dual role passed: listener 49151 retained across eight ephemeral scans, other-client responses, own-MAC exclusion and scan-failure cleanup. Held sockets only.");
}
