#pragma once
#include "lvgl.h"

/* Shared footprint, field alignment and numeric ordering for every input sheet. */
enum { PANEL_KEYBOARD_HEIGHT=246, PANEL_INPUT_TOP=84, PANEL_INPUT_HEIGHT=52 };
static inline lv_obj_t *panel_keyboard_create(lv_obj_t *parent,lv_obj_t *input,bool number)
{
    lv_obj_t *keyboard=lv_keyboard_create(parent);
    if(number){
        static const char *map[]={"1","2","3","\n","4","5","6","\n","7","8","9","\n",".","0",LV_SYMBOL_BACKSPACE,"\n",LV_SYMBOL_CLOSE,LV_SYMBOL_OK,""};
        static const lv_btnmatrix_ctrl_t controls[]={1,1,1,1,1,1,1,1,1,1,1,1,2,1};
        lv_keyboard_set_map(keyboard,LV_KEYBOARD_MODE_NUMBER,map,controls);
        lv_keyboard_set_mode(keyboard,LV_KEYBOARD_MODE_NUMBER);
    }
    lv_obj_set_size(keyboard,480,PANEL_KEYBOARD_HEIGHT);
    lv_obj_align(keyboard,LV_ALIGN_BOTTOM_MID,0,0);
    lv_keyboard_set_textarea(keyboard,input);
    return keyboard;
}
