#pragma once
#include "panel_keyboard.h"
#include "panel_i18n.h"
#include <stdio.h>
#include <string.h>

typedef struct {
    lv_obj_t *octets[4], *keyboard;
    unsigned active;
    bool replace;
} panel_ipv4_editor_t;

static inline bool panel_ipv4_octet_valid(const char *text)
{
    const size_t length=strlen(text);
    if(!length || length>3 || (length>1 && text[0]=='0'))return false;
    unsigned value=0;
    for(size_t i=0;i<length;++i){if(text[i]<'0'||text[i]>'9')return false;value=value*10+text[i]-'0';}
    return value<=255;
}
static inline void panel_ipv4_select(panel_ipv4_editor_t *editor,unsigned index)
{
    editor->active=index;editor->replace=true;
    for(unsigned i=0;i<4;++i){
        if(i==index)lv_obj_add_state(editor->octets[i],LV_STATE_FOCUSED);
        else lv_obj_clear_state(editor->octets[i],LV_STATE_FOCUSED);
    }
    lv_keyboard_set_textarea(editor->keyboard,editor->octets[index]);
}
static void panel_ipv4_focus(lv_event_t *event)
{
    panel_ipv4_editor_t *editor=lv_event_get_user_data(event);
    for(unsigned i=0;i<4;++i)if(lv_event_get_target(event)==editor->octets[i])panel_ipv4_select(editor,i);
}
static void panel_ipv4_key(lv_event_t *event)
{
    panel_ipv4_editor_t *editor=lv_event_get_user_data(event);
    const uint16_t selected=lv_btnmatrix_get_selected_btn(editor->keyboard);
    if(selected==LV_BTNMATRIX_BTN_NONE)return;
    const char *key=lv_btnmatrix_get_btn_text(editor->keyboard,selected);
    lv_obj_t *input=editor->octets[editor->active];
    if(!strcmp(key,LV_SYMBOL_OK)){lv_event_send(editor->keyboard,LV_EVENT_READY,NULL);return;}
    if(!strcmp(key,LV_SYMBOL_CLOSE)){lv_event_send(editor->keyboard,LV_EVENT_CANCEL,NULL);return;}
    if(!strcmp(key,".")){
        /* A dot after automatic advance must not skip a prefilled octet. */
        if(!editor->replace && panel_ipv4_octet_valid(lv_textarea_get_text(input)) && editor->active<3)panel_ipv4_select(editor,editor->active+1);
    }else if(!strcmp(key,LV_SYMBOL_BACKSPACE)){
        if(editor->replace){lv_textarea_set_text(input,"");editor->replace=false;}
        else{
            if(!lv_textarea_get_text(input)[0] && editor->active){panel_ipv4_select(editor,editor->active-1);editor->replace=false;input=editor->octets[editor->active];}
            lv_textarea_del_char(input);
        }
    }else if(key[0]>='0' && key[0]<='9' && !key[1]){
        if(editor->replace)lv_textarea_set_text(input,"");
        editor->replace=false;lv_textarea_add_text(input,key);
        const char *text=lv_textarea_get_text(input);
        if(strlen(text)==3 && panel_ipv4_octet_valid(text) && editor->active<3)panel_ipv4_select(editor,editor->active+1);
    }
}
static inline void panel_ipv4_create(panel_ipv4_editor_t *editor,lv_obj_t *parent,const char *value)
{
    memset(editor,0,sizeof(*editor));
    const char *cursor=value;
    for(unsigned i=0;i<4;++i){
        char text[4]={0};unsigned used=0;
        while(*cursor && *cursor!='.' && used<3)text[used++]=*cursor++;
        if(*cursor=='.')++cursor;
        lv_obj_t *input=editor->octets[i]=lv_textarea_create(parent);
        lv_obj_set_scrollbar_mode(input,LV_SCROLLBAR_MODE_OFF);
        lv_textarea_set_one_line(input,true);lv_textarea_set_max_length(input,3);
        lv_textarea_set_accepted_chars(input,"0123456789");lv_textarea_set_text(input,text);
        lv_obj_set_size(input,88,PANEL_INPUT_HEIGHT);lv_obj_set_pos(input,16+120*i,PANEL_INPUT_TOP);
        lv_obj_set_style_text_font(input,panel_font(26),0);lv_obj_set_style_text_align(input,LV_TEXT_ALIGN_CENTER,0);
        lv_obj_add_event_cb(input,panel_ipv4_focus,LV_EVENT_PRESSED,editor);
        if(i<3){lv_obj_t *dot=lv_label_create(parent);panel_label_content(dot,".");lv_obj_set_style_text_font(dot,panel_font(26),0);lv_obj_set_pos(dot,112+120*i,PANEL_INPUT_TOP+9);}
    }
    editor->keyboard=panel_keyboard_create(parent,editor->octets[0],true);
    lv_obj_remove_event_cb(editor->keyboard,lv_keyboard_def_event_cb);
    lv_obj_add_event_cb(editor->keyboard,panel_ipv4_key,LV_EVENT_VALUE_CHANGED,editor);
    panel_ipv4_select(editor,0);
}
static inline bool panel_ipv4_read(const panel_ipv4_editor_t *editor,char output[16],bool optional)
{
    bool empty=true;
    for(unsigned i=0;i<4;++i)if(lv_textarea_get_text(editor->octets[i])[0])empty=false;
    if(empty && optional){output[0]=0;return true;}
    for(unsigned i=0;i<4;++i)if(!panel_ipv4_octet_valid(lv_textarea_get_text(editor->octets[i])))return false;
    const int length=snprintf(output,16,"%s.%s.%s.%s",lv_textarea_get_text(editor->octets[0]),lv_textarea_get_text(editor->octets[1]),lv_textarea_get_text(editor->octets[2]),lv_textarea_get_text(editor->octets[3]));
    return length>0 && length<16;
}
