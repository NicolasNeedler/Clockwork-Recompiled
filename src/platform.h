#include <SDL.h>
#include "snes_netplay.h"
static SDL_mutex *apu;
struct SpcPlayer *g_spc_player;
void RtlApuLock(void){SDL_LockMutex(apu);}
void RtlApuUnlock(void){SDL_UnlockMutex(apu);}
int snes_netplay_active(void){return 0;}
void snes_netplay_note_slow_operation(const char *op,uint64_t ms){
    fprintf(stderr,"%s: %llu ms\n",op,(unsigned long long)ms);
}
void Die(const char *error){
#ifdef __SWITCH__
    FILE *log=fopen("sdmc:/switch/ClockTowerFixed/error.log","a");
    if(log){fprintf(log,"%s\n",error);fclose(log);}
#endif
    fprintf(stderr,"%s\n",error);
    exit(5);
}
