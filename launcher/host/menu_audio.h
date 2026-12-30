// PCM from the original title menu, captured before master gain.
// A second SDL stream keeps the frozen game's output queue intact.
static int volume=100, prefs_enabled, pause_probe;
static SDL_AudioDeviceID menu_device;
static void master_pcm(int16_t *p,int n,int level);
// Generated in a private local replay only, never linked into the executable.
static int16_t move_pcm[32000],option_pcm[32000];
static int move_size,option_size;
static FILE *open_local(const char *,const char *);
static int read_cue(const char *file,int16_t *dst){
    FILE *f=open_local(file,"rb");
    if(!f)return 0;
    int n=(int)fread(dst,4,16000,f);
    int ok=feof(f)&&!ferror(f);
    fclose(f);
    return ok?n*2:0;
}
static const int16_t *voice;
static int remaining, gain, effect, effect_peak;
static void SDLCALL menu_mix(void *unused,Uint8 *stream,int len){
    (void)unused;
    memset(stream,0,len);
    int count=SDL_min(remaining,len/2);
    if(!count)return;
    memcpy(stream,voice,count*2);
    master_pcm((int16_t*)stream,count,gain);
    voice+=count;remaining-=count;
    if(pause_probe){
        int peak=0;
        for(int i=0;i<count;i++)peak=SDL_max(peak,abs((int)((int16_t*)stream)[i]));
        if(peak>effect_peak)effect_peak=peak;
        if(!remaining)printf("SFX played=%d gain=%d peak=%d\n",effect,gain,effect_peak);
    }
}
static void menu_open(SDL_AudioSpec want){
    move_size=read_cue("nav.local",move_pcm);
    option_size=read_cue("option.local",option_pcm);
    if(!move_size || !option_size)return;
    want.callback=menu_mix;
    want.samples=512;
    menu_device=SDL_OpenAudioDevice(NULL,0,&want,NULL,0);
    if(menu_device)SDL_PauseAudioDevice(menu_device,0);
    else fprintf(stderr,"Menu audio unavailable: %s\n",SDL_GetError());
}
static void menu_sound(int confirm){
    if(!menu_device)return;
    SDL_LockAudioDevice(menu_device);
    gain=volume;
    voice=confirm?option_pcm:move_pcm;
    remaining=confirm?option_size:move_size;
    effect=confirm;effect_peak=0;
    SDL_UnlockAudioDevice(menu_device);
    if(pause_probe)printf("SFX trigger=%d volume=%d\n",confirm,volume);
}
static void menu_close(void){
    if(!menu_device)return;
    for(int i=0;i<36;i++){
        SDL_LockAudioDevice(menu_device);
        int busy=remaining;
        SDL_UnlockAudioDevice(menu_device);
        if(!busy)break;
        SDL_Delay(5);
    }
    SDL_CloseAudioDevice(menu_device);
}
