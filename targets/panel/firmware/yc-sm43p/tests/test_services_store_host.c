#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#define PANEL_SERVICES_STORE_HOST 1
#define CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE 1
#include "profile-host/nvs_flash.h"
#include "profile-host/freertos/semphr.h"
#include "../main/panel_services.h"
static uint8_t durable[PANEL_SERVICES_RECORD_BYTES], staged[PANEL_SERVICES_RECORD_BYTES];
static size_t durable_size;
static unsigned writes, releases, namespace_writes, open_handles;
static int handle_mode;
static bool namespace_present, open_error;
static bool allowed=true, busy, https=true, set_error, commit_error, after_effect, read_error, mismatch;
SemaphoreHandle_t xSemaphoreCreateMutex(void) {return calloc(1,sizeof(int));}
int xSemaphoreTake(SemaphoreHandle_t lock,int timeout) {(void)timeout;if(*lock)return 0;*lock=1;return 1;}
void xSemaphoreGive(SemaphoreHandle_t lock) {assert(*lock==1);*lock=0;}
esp_err_t nvs_open_from_partition(const char *part,const char *name,int mode,nvs_handle_t *handle)
{
    assert(!strcmp(part,"panel_cfg")&&!strcmp(name,"advatek_svc")&&!open_handles);
    if(open_error)return ESP_FAIL;
    if(!namespace_present){
        if(mode==NVS_READONLY)return ESP_ERR_NVS_NOT_FOUND;
        assert(mode==NVS_READWRITE);namespace_present=true;++namespace_writes;
    }
    handle_mode=mode;++open_handles;*handle=1;return ESP_OK;
}
void nvs_close(nvs_handle_t handle) {assert(handle==1&&open_handles==1);--open_handles;}
esp_err_t nvs_get_blob(nvs_handle_t handle,const char *key,void *out,size_t *size)
{assert(handle==1&&open_handles==1&&!strcmp(key,"settings"));if(read_error)return ESP_FAIL;if(!durable_size)return ESP_ERR_NVS_NOT_FOUND;assert(*size>=durable_size);memcpy(out,durable,durable_size);*size=durable_size;if(mismatch)((uint8_t *)out)[0]^=1;return ESP_OK;}
esp_err_t nvs_set_blob(nvs_handle_t handle,const char *key,const void *data,size_t size)
{assert(handle==1&&open_handles==1&&handle_mode==NVS_READWRITE&&!strcmp(key,"settings")&&size==sizeof(staged));++writes;memcpy(staged,data,size);return set_error?ESP_FAIL:ESP_OK;}
esp_err_t nvs_commit(nvs_handle_t handle)
{assert(handle==1&&open_handles==1&&handle_mode==NVS_READWRITE);if(!commit_error||after_effect){memcpy(durable,staged,sizeof(durable));durable_size=sizeof(durable);}return commit_error?ESP_FAIL:ESP_OK;}
bool ota_boot_profile_write_allowed(void) {return allowed;}
bool pixlite_https_supported(void) {return https;}
bool pixlite_settings_reserve(void) {return !busy;}
void pixlite_settings_release(void) {++releases;}
#include "../main/panel_services.c"
static void reboot(void)
{assert(!open_handles);free(state_lock);free(write_lock);state_lock=write_lock=NULL;ready=writable=http_mode=false;open_error=set_error=commit_error=after_effect=read_error=mismatch=false;}
int main(void)
{
    panel_services_t value;
    assert(panel_services_start()==ESP_OK&&panel_services_read(&value)&&value.http&&!value.ntp_enabled&&!writes);
    assert(!strcmp(value.ntp_server,"pool.ntp.org"));
    assert(!namespace_present&&!namespace_writes&&!open_handles);
    reboot();namespace_present=true;
    assert(panel_services_start()==ESP_OK&&panel_services_read(&value)&&!writes&&!namespace_writes&&!open_handles);
    reboot();namespace_present=false;open_error=true;
    assert(panel_services_start()!=ESP_OK&&!panel_services_available()&&!namespace_writes&&!open_handles);
    reboot();assert(panel_services_start()==ESP_OK&&panel_services_read(&value));
    open_error=true;assert(panel_services_save(&value)!=ESP_OK&&!panel_services_available()&&!namespace_writes&&!writes&&!open_handles);
    assert(releases==1);releases=0;
    reboot();assert(panel_services_start()==ESP_OK&&panel_services_read(&value));
    value.http=false;value.ntp_enabled=true;strcpy(value.ntp_server,"192.0.2.123");
    allowed=false;assert(panel_services_save(&value)!=ESP_OK&&!writes);allowed=true;
    busy=true;assert(panel_services_save(&value)!=ESP_OK&&!writes);busy=false;
    https=false;assert(panel_services_save(&value)!=ESP_OK&&!writes);https=true;
    assert(panel_services_save(&value)==ESP_OK&&writes==1&&releases==1&&!panel_services_http());
    assert(namespace_present&&namespace_writes==1&&!open_handles);
    assert(panel_services_save(&value)!=ESP_OK&&writes==1);
    reboot();assert(panel_services_start()==ESP_OK&&panel_services_read(&value));
    assert(value.revision==2&&!value.http&&value.ntp_enabled&&!strcmp(value.ntp_server,"192.0.2.123"));
    value.http=true;value.ntp_enabled=false;assert(panel_services_save(&value)==ESP_OK);
    reboot();assert(panel_services_start()==ESP_OK&&panel_services_read(&value)&&value.http&&!value.ntp_enabled);
    for(unsigned fault=0;fault<5;++fault){
        const unsigned before=writes;value.ntp_enabled=!value.ntp_enabled;
        set_error=fault==0;commit_error=fault==1||fault==2;after_effect=fault==2;read_error=fault==3;mismatch=fault==4;
        assert(panel_services_save(&value)!=ESP_OK&&writes==before+1&&!panel_services_available());
        assert(!panel_services_read(&value)&&panel_services_save(&value)!=ESP_OK&&writes==before+1);
        reboot();assert(panel_services_start()==ESP_OK&&panel_services_read(&value));
    }
    reboot();durable[0]^=1;assert(panel_services_start()!=ESP_OK&&!panel_services_read(&value)&&!panel_services_http());
    reboot();assert(namespace_writes==1);puts("Network services storage passed: no startup namespace/blob writes, closed read/save handles, open failures, HTTP/NTP persistence, stale/busy/trial refusal, five uncertain writes quarantined and corrupt storage refused.");
}
