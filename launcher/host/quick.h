#pragma once
#include "snes/saveload.h"
#include <errno.h>

uint32_t ct_beam_state(void);
void ct_beam_restore(uint32_t state);
static uint32_t loaded_beam;
static int quick_request,quick_test,quick_ok;
static const char *notice;
static Uint64 notice_end;
static int32_t saved_controls[6];

static void save_extra(SaveLoadInfo *s){
    uint32_t beam=ct_beam_state();
    int32_t control[6]={0};
#ifndef __SWITCH__
    control[0]=pause_requested;
    // Keep the six-word CTQUICK1 layout. Bit 0 remains the input mode.
    // During transitions the aperture can outlive the room cursor.
    control[1]=!!in_game | (source.w==full_frame.w ? 2 : 4);
    control[2]=run_dir;
    control[3]=run_target;
    control[4]=edge_dx;
    control[5]=edge_dy;
#endif
    s->func(s,&beam,sizeof beam);
    s->func(s,control,sizeof control);
    RtlSaveExecutionState(s);
}
static void load_extra(SaveLoadInfo *s,uint32_t version){
    s->func(s,&loaded_beam,sizeof loaded_beam);
    s->func(s,saved_controls,sizeof saved_controls);
    if(!(loaded_beam&0xffffff) || loaded_beam>>25 || !RtlLoadExecutionState(s) ||
       RtlStateBytesRemaining(s)!=0)RtlStateStreamFail(s);
}
static void resume_extra(uint32_t version){
    RtlApplyExecutionState();
    ct_beam_restore(loaded_beam);
#ifndef __SWITCH__
    release_mouse();
    menu_visible=0;
    pause_requested=saved_controls[0];
    in_game=saved_controls[1]&1;
    // Legacy slots only have the in-game flag. A live cursor/title below
    // takes precedence, otherwise restore the aperture before the next draw.
    int aperture=saved_controls[1]&6;
    source=(aperture==4 || (!aperture && in_game)) ? room_frame : full_frame;
    run_dir=saved_controls[2];
    run_target=saved_controls[3];
    edge_dx=saved_controls[4];
    edge_dy=saved_controls[5];
#endif
    active_picture();
}
static void register_game(void){
    static RtlGameInfo info;
    info=kGameInfo;
    info.state_save_extra=save_extra;
    info.state_load_extra=load_extra;
    info.on_state_loaded=resume_extra;
    RtlRegisterGame(&info);
}

// File envelope: format, exact cartridge identity, serialized state, digest.
enum { PREFIX=40, CHECKSUM=32 };
static unsigned char *snapshot(size_t *size){
    *size=RtlSaveSnapshotToMemory(NULL,0);
    if(!*size || *size>8*1024*1024)return NULL;
    unsigned char *buf=malloc(PREFIX+*size+CHECKSUM);
    if(!buf)return NULL;
    memcpy(buf,"CTQUICK1",8);
    memcpy(buf+8,snes_program_module_active()->rom_sha256,32);
    if(RtlSaveSnapshotToMemory(buf+PREFIX,*size)!=*size){free(buf);return NULL;}
    sha256_compute(buf,PREFIX+*size,buf+PREFIX+*size);
    return buf;
}
static const char *quick_action(int load,SDL_AudioDeviceID audio){
    char file[80];
    snprintf(file,sizeof file,"%s-%s.quick",quick_test?"test":"ClockTower",codes[language]);
    quick_ok=0;
    if(!ct_beam_state())return "NOT READY";
    size_t size;
    unsigned char *current=snapshot(&size);
    if(!current)return "STATE ERROR";
    size_t total=PREFIX+size+CHECKSUM;
    if(!load){
        quick_ok=atomic_save(file,current,total);
        free(current);
        return quick_ok?"SAVED":"SAVE ERROR";
    }
    FILE *f=open_local(file,"rb");
    if(!f){int missing=errno==ENOENT;free(current);return missing?"NO SAVE":"LOAD ERROR";}
    unsigned char *buf=malloc(total);
    int valid=buf && fread(buf,1,total,f)==total && fgetc(f)==EOF && !ferror(f);
    fclose(f);
    if(valid){
        unsigned char digest[32];
        sha256_compute(buf,PREFIX+size,digest);
        valid=!memcmp(buf,current,PREFIX) && !memcmp(buf+PREFIX+size,digest,32);
    }
    if(valid){
        // Preserve the last battery save until the game itself changes SRAM.
        flush_save();
        quick_ok=RtlLoadSnapshotFromMemory(buf+PREFIX,size);
        if(quick_ok && save_ready)memcpy(previous_save,g_sram,sizeof previous_save);
        if(!quick_ok && !RtlLoadSnapshotFromMemory(current+PREFIX,size))
            Die("Snapshot recovery failed");
        if(audio)SDL_ClearQueuedAudio(audio);
    }
    free(buf);
    free(current);
    return quick_ok?"LOADED":"LOAD ERROR";
}
static void show_notice(uint32_t *surface){
    int x=source.x+source.w-8*(int)strlen(notice)-7;
    int y=source.y+source.h-23;
    for(int j=y-2;j<y+19;j++)
        memset(&surface[j*256+x-4],0,(8*strlen(notice)+8)*sizeof(*pixels));
    lettering(surface,notice,x,y,1);
}

