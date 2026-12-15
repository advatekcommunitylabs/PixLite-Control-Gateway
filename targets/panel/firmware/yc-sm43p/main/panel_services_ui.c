#include "panel_services_ui.h"
#include "panel_services.h"
#include "panel_i18n.h"
#include "panel_spacing.h"
#include "panel_keyboard.h"
#include "pixlite_verify.h"
#include "profile_auth.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

static struct {
    lv_obj_t *screen, *transport, *enabled, *server, *message, *save, *back, *field, *input, *keyboard, *field_error;
    lv_timer_t *timer;
    panel_services_ui_ops_t ops;
    panel_services_t draft;
    unsigned generation;
    bool saving, closing, uncertain;
    int64_t deadline;
    esp_err_t result;
    atomic_bool done;
} services_ui;

bool panel_services_ui_is_open(void) { return services_ui.screen != NULL; }
static bool svc_authorized(void)
{
    return services_ui.generation && services_ui.generation == profile_auth_generation() && services_ui.ops.authorized();
}
void panel_services_ui_close(void)
{
    if (!services_ui.screen) return;
    if (services_ui.saving) {
        services_ui.closing = true;lv_obj_add_flag(services_ui.screen, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_parent(services_ui.screen, lv_layer_top());return;
    }
    lv_obj_del(services_ui.screen); if (services_ui.timer) lv_timer_del(services_ui.timer); memset(&services_ui, 0, sizeof(services_ui));
}
static void svc_back(lv_event_t *event) { (void)event;if (!services_ui.saving) panel_services_ui_close(); }
static void svc_activity(lv_event_t *event) { (void)event;if (svc_authorized()) services_ui.ops.activity(); }
static void svc_finish_field(lv_event_t *event)
{
    if (!services_ui.field || !svc_authorized()) return;
    services_ui.ops.activity();
    if (lv_event_get_code(event) == LV_EVENT_READY) {
        const char *value = lv_textarea_get_text(services_ui.input);
        panel_services_t candidate = services_ui.draft;
        snprintf(candidate.ntp_server, sizeof(candidate.ntp_server), "%s", value);
        if (!panel_services_valid(&candidate)) {panel_label_static(services_ui.field_error, "Use an IPv4 address or DNS hostname.");return;}
        services_ui.draft = candidate; panel_label_content(lv_obj_get_child(services_ui.server, 0), services_ui.draft.ntp_server);
    }
    lv_obj_del(services_ui.field);services_ui.field = services_ui.input = services_ui.keyboard = services_ui.field_error = NULL;
}
static void svc_edit_server(lv_event_t *event)
{
    (void)event;if (services_ui.saving || services_ui.uncertain || services_ui.field || !svc_authorized()) return;
    services_ui.ops.activity();
    services_ui.field = lv_obj_create(services_ui.screen);lv_obj_remove_style_all(services_ui.field);lv_obj_set_size(services_ui.field,480,480);
    lv_obj_set_style_bg_color(services_ui.field,lv_color_hex(services_ui.ops.background),0);lv_obj_set_style_bg_opa(services_ui.field,LV_OPA_COVER,0);
    lv_obj_clear_flag(services_ui.field,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *label=lv_label_create(services_ui.field);panel_label_static(label,"NTP server");
    lv_obj_set_style_text_font(label,panel_font(20),0);lv_obj_set_style_text_color(label,lv_color_hex(services_ui.ops.text),0);lv_obj_set_pos(label,16,16);
    services_ui.input=lv_textarea_create(services_ui.field);lv_textarea_set_one_line(services_ui.input,true);lv_textarea_set_max_length(services_ui.input,PANEL_NTP_SERVER_BYTES-1);
    lv_obj_set_pos(services_ui.input,16,PANEL_INPUT_TOP);lv_obj_set_size(services_ui.input,448,PANEL_INPUT_HEIGHT);lv_textarea_set_text(services_ui.input,services_ui.draft.ntp_server);
    services_ui.field_error=lv_label_create(services_ui.field);panel_label_static(services_ui.field_error,"");lv_obj_set_pos(services_ui.field_error,16,156);lv_obj_set_width(services_ui.field_error,448);lv_obj_set_style_text_font(services_ui.field_error,panel_font(16),0);
    services_ui.keyboard=panel_keyboard_create(services_ui.field,services_ui.input,false);
    lv_obj_add_event_cb(services_ui.keyboard,svc_finish_field,LV_EVENT_READY,NULL);lv_obj_add_event_cb(services_ui.keyboard,svc_finish_field,LV_EVENT_CANCEL,NULL);
    lv_obj_add_event_cb(services_ui.keyboard,svc_activity,LV_EVENT_VALUE_CHANGED,NULL);
}
static esp_err_t svc_store(void *context)
{
    (void)context;
    return esp_timer_get_time() < services_ui.deadline ? panel_services_save(&services_ui.draft) : ESP_ERR_INVALID_STATE;
}
static void svc_worker(void *context)
{
    (void)context;services_ui.result=profile_auth_apply(services_ui.generation,svc_store,NULL);atomic_store(&services_ui.done,true);vTaskDelete(NULL);
}
static void svc_save(lv_event_t *event)
{
    (void)event;if (services_ui.saving || services_ui.uncertain || services_ui.field || !svc_authorized()) return;
    services_ui.ops.activity();
    services_ui.draft.http=lv_dropdown_get_selected(services_ui.transport)==0;
    services_ui.draft.ntp_enabled=lv_obj_has_state(services_ui.enabled,LV_STATE_CHECKED);
    const uint32_t remaining=services_ui.ops.remaining_ms();
    services_ui.deadline=esp_timer_get_time()+(int64_t)(remaining<5000?remaining:5000)*1000;
    services_ui.saving=true;atomic_store(&services_ui.done,false);lv_obj_add_state(services_ui.save,LV_STATE_DISABLED);lv_obj_add_state(services_ui.back,LV_STATE_DISABLED);
    lv_obj_add_state(services_ui.transport,LV_STATE_DISABLED);lv_obj_add_state(services_ui.enabled,LV_STATE_DISABLED);lv_obj_add_state(services_ui.server,LV_STATE_DISABLED);
    panel_label_static(services_ui.message,"Saving...");
    if(xTaskCreate(svc_worker,"service-save",4096,NULL,3,NULL)!=pdPASS){services_ui.result=ESP_ERR_NO_MEM;atomic_store(&services_ui.done,true);}
}
static void svc_poll(lv_timer_t *timer)
{
    (void)timer;
    if(services_ui.saving&&atomic_load(&services_ui.done)){
        services_ui.saving=false;
        if(services_ui.closing||!svc_authorized()){panel_services_ui_close();return;}
        services_ui.uncertain=services_ui.result!=ESP_OK;
        if(!services_ui.uncertain)panel_services_read(&services_ui.draft);
        panel_label_static(services_ui.message,services_ui.uncertain?"Save unconfirmed. Close and reopen settings.":"Saved");
        lv_obj_clear_state(services_ui.back,LV_STATE_DISABLED);
        if(!services_ui.uncertain){lv_obj_clear_state(services_ui.save,LV_STATE_DISABLED);lv_obj_clear_state(services_ui.transport,LV_STATE_DISABLED);lv_obj_clear_state(services_ui.enabled,LV_STATE_DISABLED);lv_obj_clear_state(services_ui.server,LV_STATE_DISABLED);}
    }
    if(!services_ui.saving&&!svc_authorized())panel_services_ui_close();
}
void panel_services_ui_open(lv_obj_t *parent,unsigned generation,const panel_services_ui_ops_t *ops)
{
    if(services_ui.screen||!parent||!ops||!generation||!ops->authorized()||!panel_services_read(&services_ui.draft))return;
    services_ui.ops=*ops;services_ui.generation=generation;
    services_ui.screen=lv_obj_create(parent);lv_obj_remove_style_all(services_ui.screen);lv_obj_set_size(services_ui.screen,480,480);
    lv_obj_set_style_bg_color(services_ui.screen,lv_color_hex(ops->background),0);lv_obj_set_style_bg_opa(services_ui.screen,LV_OPA_COVER,0);
    lv_obj_clear_flag(services_ui.screen,LV_OBJ_FLAG_SCROLLABLE);lv_obj_add_flag(services_ui.screen,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *title=lv_label_create(services_ui.screen);panel_label_static(title,"Network services");lv_obj_set_pos(title,16,16);
    lv_obj_set_style_text_font(title,panel_font(20),0);lv_obj_set_style_text_color(title,lv_color_hex(ops->text),0);
    services_ui.back=ops->button(services_ui.screen,"Back",96,44);panel_header_action(services_ui.back);lv_obj_add_event_cb(services_ui.back,svc_back,LV_EVENT_SHORT_CLICKED,NULL);
    lv_obj_t *label=lv_label_create(services_ui.screen);panel_label_static(label,"PixLite API");lv_obj_set_pos(label,16,82);
    services_ui.transport=lv_dropdown_create(services_ui.screen);lv_dropdown_set_options(services_ui.transport,pixlite_https_supported()?"HTTP\nHTTPS":"HTTP");
    lv_dropdown_set_selected(services_ui.transport,services_ui.draft.http?0:1);lv_obj_set_pos(services_ui.transport,220,68);lv_obj_set_size(services_ui.transport,244,44);
    services_ui.enabled=lv_checkbox_create(services_ui.screen);lv_checkbox_set_text(services_ui.enabled,panel_translate("Enable NTP time sync"));lv_obj_set_pos(services_ui.enabled,16,148);
    if(services_ui.draft.ntp_enabled)lv_obj_add_state(services_ui.enabled,LV_STATE_CHECKED);
    label=lv_label_create(services_ui.screen);panel_label_static(label,"NTP server");lv_obj_set_pos(label,16,205);
    services_ui.server=ops->button(services_ui.screen,services_ui.draft.ntp_server,280,44);lv_obj_set_pos(services_ui.server,184,190);lv_obj_add_event_cb(services_ui.server,svc_edit_server,LV_EVENT_SHORT_CLICKED,NULL);
    panel_label_content(lv_obj_get_child(services_ui.server,0),services_ui.draft.ntp_server);
    lv_obj_t *server_label=lv_obj_get_child(services_ui.server,0);lv_label_set_long_mode(server_label,LV_LABEL_LONG_DOT);lv_obj_set_width(server_label,256);
    services_ui.message=lv_label_create(services_ui.screen);panel_label_static(services_ui.message,"HTTP is unencrypted. Use a trusted network.");lv_obj_set_pos(services_ui.message,16,266);lv_obj_set_width(services_ui.message,448);lv_obj_set_style_text_font(services_ui.message,panel_font(16),0);
    services_ui.save=ops->button(services_ui.screen,"Save",216,48);panel_footer_action(services_ui.save,true);ops->primary(services_ui.save);lv_obj_add_event_cb(services_ui.save,svc_save,LV_EVENT_SHORT_CLICKED,NULL);
    for(unsigned i=0;i<3;++i)lv_obj_add_event_cb(i==0?services_ui.transport:i==1?services_ui.enabled:services_ui.server,svc_activity,LV_EVENT_VALUE_CHANGED,NULL);
    services_ui.timer=lv_timer_create(svc_poll,100,NULL);
}
