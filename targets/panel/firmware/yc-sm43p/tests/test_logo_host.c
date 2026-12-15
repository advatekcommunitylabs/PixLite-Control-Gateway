#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "profile-host/nvs_flash.h"
#include "profile-host/freertos/semphr.h"
#include "../main/panel_logo.h"
#include "logo_fixture.h"
static uint8_t durable[PANEL_LOGO_BYTES], pending[PANEL_LOGO_BYTES];
static size_t durable_size, pending_size;
static unsigned writes, namespace_writes, open_handles;
static int handle_mode;
static bool namespace_present, open_error;
static bool allowed=true, set_error, commit_error, after_effect, read_error, mismatch;
SemaphoreHandle_t xSemaphoreCreateMutex(void) { return calloc(1,sizeof(int)); }
void xSemaphoreTake(SemaphoreHandle_t lock,int timeout) {assert(timeout==0 && !(*lock)++);}
void xSemaphoreGive(SemaphoreHandle_t lock) {assert(*lock==1);--*lock;}
esp_err_t nvs_open_from_partition(const char *part,const char *name,int mode,nvs_handle_t *handle)
{
    assert(!strcmp(part,"panel_cfg")&&!strcmp(name,"advatek_logo")&&!open_handles);
    if(open_error)return ESP_FAIL;
    if(!namespace_present){
        if(mode==NVS_READONLY)return ESP_ERR_NVS_NOT_FOUND;
        assert(mode==NVS_READWRITE);namespace_present=true;++namespace_writes;
    }
    handle_mode=mode;++open_handles;*handle=1;return ESP_OK;
}
void nvs_close(nvs_handle_t handle) {assert(handle==1&&open_handles==1);--open_handles;}
esp_err_t nvs_get_blob(nvs_handle_t handle,const char *key,void *out,size_t *size)
{
    assert(handle==1 && open_handles==1 && !strcmp(key,"image"));
    if(read_error)return ESP_FAIL;
    if(!durable_size)return ESP_ERR_NVS_NOT_FOUND;
    if(*size<durable_size)return ESP_ERR_INVALID_STATE;
    memcpy(out,durable,durable_size);*size=durable_size;
    if(mismatch)((uint8_t *)out)[0]^=1;
    return ESP_OK;
}
esp_err_t nvs_set_blob(nvs_handle_t handle,const char *key,const void *data,size_t size)
{assert(handle==1 && open_handles==1 && handle_mode==NVS_READWRITE && !strcmp(key,"image") && size<=sizeof(pending));++writes;memcpy(pending,data,size);pending_size=size;return set_error?ESP_FAIL:ESP_OK;}
esp_err_t nvs_commit(nvs_handle_t handle)
{assert(handle==1&&open_handles==1&&handle_mode==NVS_READWRITE);if(!commit_error||after_effect){memcpy(durable,pending,pending_size);durable_size=pending_size;}return commit_error?ESP_FAIL:ESP_OK;}
bool ota_boot_profile_write_allowed(void) {return allowed;}
#define CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE 1
#include "../main/panel_logo.c"
static void reboot(void)
{
    assert(!open_handles);free(current);free(state_lock);free(write_lock);current=NULL;state_lock=write_lock=NULL;
    ready=writable=false;current_size=0;open_error=set_error=commit_error=after_effect=read_error=mismatch=false;
}
int main(void)
{
    assert(panel_logo_start()==ESP_OK);
    uint8_t record[PANEL_LOGO_BYTES];size_t size=sizeof(record);uint32_t version;
    assert(panel_logo_read(record,&size)==ESP_OK && size==16 && panel_logo_record_revision(record)==0);
    assert(!namespace_present&&!namespace_writes&&!writes&&!open_handles);
    reboot();namespace_present=true;
    assert(panel_logo_start()==ESP_OK&&!namespace_writes&&!writes&&!open_handles);
    reboot();namespace_present=false;open_error=true;
    assert(panel_logo_start()!=ESP_OK&&panel_logo_version(&version)!=ESP_OK&&!open_handles);
    reboot();assert(panel_logo_start()==ESP_OK);
    uint8_t input[sizeof(logo_fixture)];memcpy(input,logo_fixture,sizeof(input));input[4]=0;
    allowed=false;assert(panel_logo_save(input,sizeof(input))!=ESP_OK && !writes);allowed=true;
    open_error=true;assert(panel_logo_save(input,sizeof(input))!=ESP_OK&&!namespace_writes&&!writes&&!open_handles);
    assert(panel_logo_version(&version)!=ESP_OK);
    reboot();assert(panel_logo_start()==ESP_OK);
    assert(panel_logo_save(input,sizeof(input))==ESP_OK && writes==1);
    assert(namespace_present&&namespace_writes==1&&!open_handles);
    assert(durable_size==sizeof(logo_fixture) && !memcmp(durable,logo_fixture,durable_size));
    assert(panel_logo_save(input,sizeof(input))==ESP_ERR_INVALID_VERSION && writes==1);
    uint8_t pixels[32*8*3+1];memset(pixels,0xa5,sizeof(pixels));
    assert(!panel_logo_decode(durable,durable_size,pixels,sizeof(pixels)-2) && pixels[0]==0xa5);
    assert(panel_logo_decode(durable,durable_size,pixels,sizeof(pixels)-1));
    assert(pixels[0]==0 && pixels[1]==0xf8 && pixels[2]==255 && pixels[32*8*3]==0xa5);
    assert(pixels[6*32*3+2]==0 && pixels[7*32*3+2]==128);
    uint8_t bad[sizeof(input)];memcpy(bad,input,sizeof(bad));bad[16]=0;
    assert(!panel_logo_valid(bad,sizeof(bad)) && panel_logo_save(bad,sizeof(bad))!=ESP_OK && writes==1);
    for(unsigned fault=0;fault<5;++fault){
        reboot();assert(panel_logo_start()==ESP_OK);assert(panel_logo_version(&version)==ESP_OK);
        memcpy(input,logo_fixture,sizeof(input));for(unsigned i=0;i<4;++i)input[4+i]=(uint8_t)(version>>(8*i));
        commit_error=fault<2;after_effect=fault==1;read_error=fault==2;mismatch=fault==3;set_error=fault==4;
        const unsigned before=writes;
        assert(panel_logo_save(input,sizeof(input))!=ESP_OK && writes==before+1);
        assert(panel_logo_version(&version)!=ESP_OK);
        size=sizeof(record);assert(panel_logo_read(record,&size)!=ESP_OK);
        assert(panel_logo_save(input,sizeof(input))!=ESP_OK && writes==before+1);
    }
    reboot();assert(panel_logo_start()==ESP_OK);assert(panel_logo_version(&version)==ESP_OK);
    memset(record,0,16);memcpy(record,"PLG\1",4);for(unsigned i=0;i<4;++i)record[4+i]=(uint8_t)(version>>(8*i));
    assert(panel_logo_save(record,16)==ESP_OK);reboot();assert(panel_logo_start()==ESP_OK);
    size=sizeof(record);assert(panel_logo_read(record,&size)==ESP_OK && size==16 && !panel_logo_width(record));
    reboot();durable[0]=0;assert(panel_logo_start()!=ESP_OK && panel_logo_version(&version)!=ESP_OK);
    reboot();assert(namespace_writes==1);puts("Logo storage/codec passed: no startup namespace/blob writes, closed handles, open failures, revisions, alpha, bounded decode, trial refusal, five uncertain-write failures, reboot recovery, removal and corrupt-storage refusal.");
    return 0;
}
