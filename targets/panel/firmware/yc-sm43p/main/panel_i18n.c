#include "panel_i18n.h"
#include "panel_memory.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "panel_messages.h"

enum { BINDINGS=512, OPTIONS_BYTES=1024 };
static struct binding {lv_obj_t *object;const char *options;unsigned key;bool dropdown;} *bindings;
static unsigned language,overflows;
static unsigned message_key(const char *source)
{
    unsigned lo=0,hi=sizeof(panel_messages)/sizeof(panel_messages[0]);
    if(!source)return hi;
    while(lo<hi){unsigned mid=lo+(hi-lo)/2;int comparison=strcmp(source,panel_messages[mid].source);
        if(!comparison)return mid;
        if(comparison<0)hi=mid;else lo=mid+1;}
    return sizeof(panel_messages)/sizeof(panel_messages[0]);
}
const char *panel_translate(const char *source)
{
    unsigned key=message_key(source);
    if(!language||key==sizeof(panel_messages)/sizeof(panel_messages[0]))return source?source:"";
    return language==1?panel_messages[key].fr:panel_messages[key].es;
}
static struct binding *find(lv_obj_t *object)
{if(bindings)for(unsigned i=0;i<BINDINGS;++i)if(bindings[i].object==object)return &bindings[i];return NULL;}
static void deleted(lv_event_t *event)
{struct binding *binding=find(lv_event_get_target(event));if(binding){free((void *)binding->options);memset(binding,0,sizeof(*binding));}}
static struct binding *bind(lv_obj_t *object)
{
    struct binding *binding=find(object);if(binding)return binding;
    if(!bindings)bindings=panel_memory_allocate(sizeof(*bindings)*BINDINGS);
    if(bindings)for(unsigned i=0;i<BINDINGS;++i)if(!bindings[i].object){
        bindings[i].object=object;lv_obj_add_event_cb(object,deleted,LV_EVENT_DELETE,NULL);return &bindings[i];}
    ++overflows;return NULL;
}
void panel_label_content(lv_obj_t *label,const char *content)
{struct binding *binding=find(label);if(binding)binding->key=UINT32_MAX;lv_label_set_text(label,content);}
void panel_label_static(lv_obj_t *label,const char *source)
{
    unsigned key=message_key(source);
    struct binding *binding=key<sizeof(panel_messages)/sizeof(panel_messages[0])?bind(label):find(label);
    if(binding){binding->dropdown=false;binding->key=key;}
    lv_label_set_text(label,panel_translate(source));
}
void panel_label_format(lv_obj_t *label,const char *format,...)
{
    char buffer[1024];va_list args;va_start(args,format);
    int length=vsnprintf(buffer,sizeof(buffer),panel_translate(format),args);va_end(args);
    if(length<0||length>=(int)sizeof(buffer))buffer[0]='\0';
    panel_label_content(label,buffer);
}
static void dropdown(lv_obj_t *object,const char *options)
{
    char output[OPTIONS_BYTES],line[256];size_t used=0;
    for(const char *at=options;at&&*at;){const char *end=strchr(at,'\n');size_t size=end?(size_t)(end-at):strlen(at);
        if(size>=sizeof(line))return;
        memcpy(line,at,size);line[size]=0;
        const char *translated=panel_translate(line);size=strlen(translated);
        if(used+size+2>sizeof(output))return;
        memcpy(output+used,translated,size);used+=size;
        if(end){output[used++]='\n';at=end+1;}else at=NULL;
    }
    output[used]=0;const uint16_t selected=lv_dropdown_get_selected(object);
    lv_dropdown_set_options(object,output);lv_dropdown_set_selected(object,selected);
}
void panel_dropdown_static(lv_obj_t *object,const char *options)
{
    struct binding *binding=bind(object);if(!binding){lv_dropdown_set_options(object,options);return;}
    size_t size=strlen(options);if(size>=OPTIONS_BYTES)return;
    char *copy=panel_memory_allocate(size+1);if(!copy)return;memcpy(copy,options,size+1);
    free((void *)binding->options);binding->options=copy;binding->dropdown=true;dropdown(object,copy);
}
void panel_language_apply(unsigned selected)
{
    if(selected>2 || selected==language)return;
    language=selected;
    if(bindings)for(unsigned i=0;i<BINDINGS;++i){struct binding *binding=&bindings[i];if(!binding->object)continue;
        if(binding->dropdown){if(binding->options)dropdown(binding->object,binding->options);}
        else if(binding->key<sizeof(panel_messages)/sizeof(panel_messages[0]))lv_label_set_text(binding->object,panel_translate(panel_messages[binding->key].source));}
    if(lv_disp_get_default())lv_obj_invalidate(lv_scr_act());
}
unsigned panel_language_current(void){return language;}
size_t panel_language_bindings(void){size_t count=0;if(bindings)for(unsigned i=0;i<BINDINGS;++i)count+=bindings[i].object!=NULL;return count;}
unsigned panel_language_overflows(void){return overflows;}

#define FONT(size) LV_FONT_DECLARE(panel_latin_##size);
FONT(12) FONT(14) FONT(16) FONT(18) FONT(20) FONT(26)
#undef FONT
const lv_font_t *panel_font(unsigned size)
{
    static lv_font_t fonts[6];static bool initialized;
    if(!initialized){
#define FONT(i,n) fonts[i]=lv_font_montserrat_##n;fonts[i].fallback=&panel_latin_##n;
        FONT(0,12) FONT(1,14) FONT(2,16) FONT(3,18) FONT(4,20) FONT(5,26)
#undef FONT
        initialized=true;
    }
    return &fonts[size==12?0:size==14?1:size==18?3:size==20?4:size==26?5:2];
}
