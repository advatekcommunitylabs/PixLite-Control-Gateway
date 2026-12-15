#include <assert.h>
#include <setjmp.h>
#include <stdio.h>
#include <string.h>
#include "../main/panel_services.h"
typedef int esp_netif_t;
typedef struct {struct {unsigned addr;} ip;} esp_netif_ip_info_t;
typedef struct {const char *server;} esp_sntp_config_t;
#define ESP_NETIF_SNTP_DEFAULT_CONFIG(name) ((esp_sntp_config_t){.server=(name)})
#define SNTP_SYNC_STATUS_COMPLETED 1
#define pdPASS 1
#define pdMS_TO_TICKS(ms) (ms)
static int64_t now;
static bool link, busy, init_fail;
static unsigned init_calls, deinit_calls, clock_attempts, clock_writes, step;
static char server[64];
static panel_services_t settings;
static void (*task)(void *);
static jmp_buf finish;
bool panel_services_read(panel_services_t *out) {*out=settings;return true;}
esp_netif_t *esp_netif_get_handle_from_ifkey(const char *name) {static int netif;assert(!strcmp(name,"ETH_DEF"));return &netif;}
bool board_ethernet_ch390_link_up(void) {return link;}
esp_err_t esp_netif_get_ip_info(esp_netif_t *netif,esp_netif_ip_info_t *info) {(void)netif;info->ip.addr=1;return ESP_OK;}
int64_t esp_timer_get_time(void) {return now;}
esp_err_t esp_netif_sntp_init(const esp_sntp_config_t *config) {++init_calls;snprintf(server,sizeof(server),"%s",config->server);return init_fail?ESP_FAIL:ESP_OK;}
void esp_netif_sntp_deinit(void) {++deinit_calls;}
void sntp_set_sync_status(int status) {assert(status==SNTP_SYNC_STATUS_COMPLETED);}
esp_err_t pixlite_set_ntp_clock(int64_t epoch,unsigned revision)
{++clock_attempts;if(busy||!settings.ntp_enabled||revision!=settings.revision)return ESP_ERR_INVALID_STATE;assert(epoch>=1800000000);++clock_writes;return ESP_OK;}
int xTaskCreate(void (*worker)(void *),const char *name,unsigned stack,void *arg,unsigned priority,void *handle)
{assert(!strcmp(name,"panel-time")&&stack==4096&&priority==2&&!arg&&!handle);task=worker;return pdPASS;}
static void vTaskDelay(unsigned ms);
#include "../main/panel_time.c"
static void packet(int64_t epoch) {struct timeval value={.tv_sec=epoch,.tv_usec=0};sntp_sync_time(&value);}
static void vTaskDelay(unsigned ms)
{
    assert(ms==250);now+=(int64_t)ms*1000;
    switch(++step){
    case 1:assert(!init_calls&&!clock_writes&&!strcmp(panel_time_status(),"off"));settings.ntp_enabled=true;break;
    case 2:assert(!init_calls&&!clock_writes&&!strcmp(panel_time_status(),"waiting"));link=true;break;
    case 3:assert(init_calls==1&&!strcmp(server,"pool.ntp.org"));busy=true;packet(1800000000);assert(!clock_attempts);break;
    case 4:assert(clock_attempts==1&&!clock_writes);busy=false;break;
    case 5:assert(clock_writes==1&&!strcmp(panel_time_status(),"synced"));packet(1800000000);settings.ntp_enabled=false;++settings.revision;break;
    case 6:assert(deinit_calls==1&&clock_writes==1&&!strcmp(panel_time_status(),"off"));packet(1800000000);settings.ntp_enabled=true;++settings.revision;strcpy(settings.ntp_server,"192.0.2.123");break;
    case 7:assert(init_calls==2&&!strcmp(server,"192.0.2.123"));packet(1800000000);++settings.revision;strcpy(settings.ntp_server,"clock.local");break;
    case 8:assert(init_calls==3&&deinit_calls==2&&clock_writes==1&&!strcmp(server,"clock.local"));packet(1800000000);now+=31000000;break;
    case 9:assert(clock_writes==1);settings.ntp_enabled=false;++settings.revision;break;
    case 10:assert(deinit_calls==3);settings.ntp_enabled=true;++settings.revision;init_fail=true;break;
    case 11:assert(init_calls==4&&!strcmp(panel_time_status(),"unavailable"));break;
    case 12:assert(init_calls==4&&!strcmp(panel_time_status(),"unavailable"));now+=30000000;init_fail=false;break;
    case 13:assert(init_calls==5&&!strcmp(panel_time_status(),"waiting"));packet(1);break;
    case 14:assert(clock_writes==1);packet(1800000000);break;
    case 15:assert(clock_writes==2&&!strcmp(panel_time_status(),"synced"));longjmp(finish,1);
    default:assert(0);
    }
}
int main(void)
{
    panel_services_defaults(&settings);assert(panel_time_start()==ESP_OK&&task);assert(panel_time_start()==ESP_OK);
    if(!setjmp(finish))task(NULL);
    puts("NTP worker passed: off means no client, Ethernet gating, deferred gated clock updates, disable/server-change rejection, stale packets and bounded failed-init retry.");
}
