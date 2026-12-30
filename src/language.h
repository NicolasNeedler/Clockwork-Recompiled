#include "program_module.h"
static const char *names[]={"ENGLISH","RUSSIAN","JAPANESE"};
#include "installed.h"
static const char *codes[]={"en","ru","jp"};
static char folder[1024];
static int language=PRIMARY, lang_test=-1;
static int lang_index(const char *s){
    for(int i=0;i<3;i++)if(!strcmp(s,codes[i]))return i;
    return -1;
}
static void data_folder(void){
#ifdef __SWITCH__
    strcpy(folder,"sdmc:/switch/ClockTowerFixed/");
#else
    char *dir=SDL_GetBasePath();
    if(!dir || strlen(dir)>=sizeof folder)Die("Application path unavailable");
    strcpy(folder,dir);
    SDL_free(dir);
#endif
}
static FILE *open_local(const char *name,const char *mode){
    char path[1152];
    snprintf(path,sizeof path,"%s%s",folder,name);
    return fopen(path,mode);
}
static void load_image(int index){
    const SnesProgramModule *m=snes_program_module_find(ids[index]);
    char path[32];
    snprintf(path,sizeof path,"%s.sfc",codes[index]);
    FILE *f=open_local(path,"rb");
    if(!m || !f || m->rom_size>sizeof rom ||
       fread(rom,1,m->rom_size,f)!=m->rom_size || fgetc(f)!=EOF ||
       !snes_program_module_rom_matches(m,rom,m->rom_size))
        Die("Missing or invalid local ROM. Run Setup.ps1 again.");
    fclose(f);
}
static int installed(int i){return i>=0 && i<3 && ids[i][0];}
static int next_language(int current,int dir){
    do current=(current+3+dir)%3;while(!installed(current));
    return current;
}
static int atomic_save(const char *name,const void *data,size_t size){
    char path[1152],next[1160],bak[1160];
    snprintf(path,sizeof path,"%s%s",folder,name);
    snprintf(next,sizeof next,"%s.tmp",path);
    snprintf(bak,sizeof bak,"%s.bak",path);
    FILE *f=fopen(next,"wb");
    if(!f){fprintf(stderr,"Cannot write %s\n",name);return 0;}
    size_t written=fwrite(data,1,size,f);
    if(fclose(f) || written!=size){fprintf(stderr,"Incomplete %s\n",name);return 0;}
    if((f=fopen(path,"rb"))){
        fclose(f);
        remove(bak);
        if(rename(path,bak)){fprintf(stderr,"Cannot back up %s\n",name);return 0;}
    }
    if(rename(next,path)){
        rename(bak,path);
        fprintf(stderr,"Cannot commit %s\n",name);
        return 0;
    }
    return 1;
}
static const char *save_names[]={"ClockTower-en.srm","ClockTower-ru.srm","ClockTower-jp.srm"};
static uint8_t previous_save[2048];
static int save_ready;
static void load_save(void){
    if(!g_sram || g_sram_size!=sizeof previous_save)return;
    FILE *f=open_local(save_names[language],"rb");
    if(f){
        int ok=fread(previous_save,1,sizeof previous_save,f)==sizeof previous_save && fgetc(f)==EOF;
        fclose(f);
        if(!ok){fprintf(stderr,"Unexpected save size. Save disabled.\n");return;}
        memcpy(g_sram,previous_save,sizeof previous_save);
    }
    memcpy(previous_save,g_sram,sizeof previous_save);
    save_ready=1;
}
static void flush_save(void){
    if(save_ready && memcmp(g_sram,previous_save,sizeof previous_save)){
        if(atomic_save(save_names[language],g_sram,sizeof previous_save))
            memcpy(previous_save,g_sram,sizeof previous_save);
    }
}
// RU menu, bank F0. Two interleaved bitplanes per 8x16 cell.
static unsigned char menu_font[26*32];
#include "font.h"
static uint32_t ink(int addr){
    unsigned c=rom[addr]+256*rom[addr+1],result=0;
    for(int j=0;j<15;j+=5){
        unsigned x=(c>>j)&31;
        result=result*256+(x<<3)+(x>>2);
    }
    return result;
}
// Companion figures, 7 columns plus spacing, same baseline and ink as the ROM.
static const unsigned char *menu_glyph(char ch){
    if(ch>='A'&&ch<='Z')return menu_font+32*(ch-'A');
    if(ch!='%'&&(ch<'0'||ch>'9'))return NULL;
    static const unsigned char shapes[11][14]={
        {28,54,34,99,65,65,65,65,65,65,99,34,54,28},
        {8,24,56,8,8,8,8,8,8,8,8,8,8,62},
        {28,54,99,65,1,1,2,4,8,16,32,64,65,127},
        {62,99,65,1,1,2,28,2,1,1,1,65,99,62},
        {2,6,6,10,10,18,18,34,66,127,2,2,2,7},
        {127,65,64,64,64,124,6,3,1,1,1,65,99,62},
        {14,24,48,32,64,64,92,98,65,65,65,99,54,28},
        {127,65,65,2,2,4,4,8,8,16,16,16,16,56},
        {28,54,99,65,65,34,28,34,65,65,65,99,54,28},
        {28,54,99,65,65,65,35,29,1,1,2,6,12,56},
        {32,81,82,82,36,4,8,8,16,18,37,37,69,2}
    };
    static unsigned char cell[11][32];
    int n=ch=='%'?10:ch-'0';
    if(!cell[n][4])for(int j=0;j<14;j++){
        unsigned bits=shapes[n][j]<<1;
        unsigned adjacent=(j?shapes[n][j-1]<<1:0)|(j<13?shapes[n][j+1]<<1:0);
        cell[n][4+j*2]=bits;
        cell[n][5+j*2]=adjacent&((bits<<1)|(bits>>1))&~bits&0xfe;
    }
    return cell[n];
}
static void lettering(uint32_t *surface,const char *text,int x,int y,int active){
    int a=active?0x3a67:0x3a5b;
    uint32_t colors[]={0,ink(a),ink(a+2),0};
    for(;*text;text++,x+=8){
        const unsigned char *glyph=menu_glyph(*text);
        if(!glyph)continue;
        for(int j=0;j<16;j++)for(int k=0;k<8;k++){
            int v=((glyph[j*2]>>(7-k))&1)+2*((glyph[j*2+1]>>(7-k))&1);
            surface[(y+j)*256+x+k]=colors[v];
        }
    }
}
static int language_y(int index){
    int n=0,k=0;
    for(int i=0;i<3;i++)if(installed(i)){n++;if(i<index)k++;}
    return 119-12*(n-1)+24*k;
}
static int language_hit(int x,int y){
    if(!screen_point(x,y,full_frame,&x,&y))return -1;
    if(x>=84 && x<172)for(int i=0;i<3;i++)
        if(installed(i) && y>=language_y(i)-3 && y<language_y(i)+21)return i;
    return -1;
}
static void present_picture(SDL_Renderer *r,SDL_Texture *texture,SDL_Texture *panels,
                            SDL_Texture *beam,SDL_Texture **mask,const uint32_t *picture){
    if(SDL_RenderClear(r))Die(SDL_GetError());
    if(display_mode!=CLEAN){
        draw_beam(r,beam,picture,source);
        draw_mask(r,mask);
        if(display_mode==CRT_MONITOR){
            if(SDL_RenderCopy(r,panels,NULL,NULL))Die(SDL_GetError());
            reflections(r,picture,source);
        }
    }else if(SDL_UpdateTexture(texture,NULL,picture,1024) ||
             SDL_RenderCopy(r,texture,&source,&glass))Die(SDL_GetError());
}
#ifndef __SWITCH__
static SDL_GameController *controller;
static void connect_controller(void){
    if(controller && !SDL_GameControllerGetAttached(controller)){
        SDL_GameControllerClose(controller);controller=NULL;
    }
    for(int i=0;!controller && i<SDL_NumJoysticks();i++)
        if(SDL_IsGameController(i))controller=SDL_GameControllerOpen(i);
}
static int controller_word(void){
    static const SDL_GameControllerButton buttons[]={
        SDL_CONTROLLER_BUTTON_A,SDL_CONTROLLER_BUTTON_X,SDL_CONTROLLER_BUTTON_BACK,
        SDL_CONTROLLER_BUTTON_START,SDL_CONTROLLER_BUTTON_DPAD_UP,SDL_CONTROLLER_BUTTON_DPAD_DOWN,
        SDL_CONTROLLER_BUTTON_DPAD_LEFT,SDL_CONTROLLER_BUTTON_DPAD_RIGHT,
        SDL_CONTROLLER_BUTTON_B,SDL_CONTROLLER_BUTTON_Y,SDL_CONTROLLER_BUTTON_LEFTSHOULDER,
        SDL_CONTROLLER_BUTTON_RIGHTSHOULDER};
    int word=0;
    if(controller)for(int j=0;j<12;j++)if(SDL_GameControllerGetButton(controller,buttons[j]))word|=1<<j;
    return word;
}
static void capture_selector(SDL_Renderer *r,int selected){
    char path[96];
    snprintf(path,sizeof path,"build/choice-%s-%s.bmp",codes[selected],display_mode==CLEAN?"clean":display_mode==CRT_FLAT?"flat":"crt");
    SDL_Surface *s=SDL_CreateRGBSurfaceWithFormat(0,1280,720,32,SDL_PIXELFORMAT_RGB888);
    if(!s || SDL_RenderReadPixels(r,NULL,s->format->format,s->pixels,s->pitch) || SDL_SaveBMP(s,path))
        Die(SDL_GetError());
    SDL_FreeSurface(s);
}
#endif
#ifndef __SWITCH__
#include "help.h"
#endif
static int choose_language(SDL_Renderer *r,SDL_Texture *texture,SDL_Texture *panels,
                           SDL_Texture *beam,SDL_Texture **mask){
    int selected=PRIMARY,confirmed=0,show_pointer=0,px=0,py=0;
    const char *pref=lang_test<0?"language.cfg":"language-test.cfg";
    FILE *f=open_local(pref,"rb");
    if(f){
        char buf[3]={0};
        if(fread(buf,1,2,f)==2 && installed(lang_index(buf)))selected=lang_index(buf);
        fclose(f);
    }
    printf("Language default=%s\n",codes[selected]);
    fflush(stdout);
    load_image(PRIMARY);
    prepare_font();
#ifndef __SWITCH__
    // Ignore SDL's initial motion notification when the pointer has not
    // moved on the desktop since this window opened.
    int initial_x,initial_y,mouse_active=lang_test>=0;
    SDL_GetGlobalMouseState(&initial_x,&initial_y);
#endif
    for(int tick=0;!confirmed;tick++){
        int delta=0,previous=selected;
#ifdef __SWITCH__
        if(!appletMainLoop())return 0;
        padUpdate(&pad);
        u64 b=padGetButtonsDown(&pad);
        if(b&(HidNpadButton_Up|HidNpadButton_StickLUp))delta=-1;
        if(b&(HidNpadButton_Down|HidNpadButton_StickLDown))delta=1;
        if(b&(HidNpadButton_Plus|HidNpadButton_A|HidNpadButton_Y))confirmed=1;
        if(b&HidNpadButton_StickL)toggle_display();
        u64 held_buttons=padGetButtons(&pad);
        if((held_buttons&HidNpadButton_Plus)&&(held_buttons&HidNpadButton_Minus))return 0;
#else
        if(lang_test>=0){
            SDL_Event e={0};
            if(tick==1 || tick==2){
                e.type=SDL_KEYDOWN;e.key.keysym.scancode=SDL_SCANCODE_F3;
            }else if(tick>=3 && tick<=4){
                e.type=tick==3?SDL_MOUSEMOTION:SDL_MOUSEBUTTONDOWN;
                if(tick==3){e.motion.x=640;e.motion.y=30+(language_y(lang_test)+8)*660/224;}
                else {e.button.x=640;e.button.y=30+(language_y(lang_test)+8)*660/224;e.button.button=SDL_BUTTON_LEFT;}
            }
            if(e.type)SDL_PushEvent(&e);
            if(tick>8)Die("Selector input timeout");
        }
#endif
        SDL_Event e;
        while(SDL_PollEvent(&e)){
            if(e.type==SDL_QUIT)return 0;
#ifndef __SWITCH__
            if(lang_test>=0 && e.window.windowID)continue;
            if(e.type==SDL_CONTROLLERDEVICEADDED || e.type==SDL_CONTROLLERDEVICEREMOVED)connect_controller();
            if(e.type==SDL_CONTROLLERBUTTONDOWN){
                int b=e.cbutton.button;
                if(b==SDL_CONTROLLER_BUTTON_DPAD_UP)delta=-1;
                if(b==SDL_CONTROLLER_BUTTON_DPAD_DOWN)delta=1;
                if(b==SDL_CONTROLLER_BUTTON_START || b==SDL_CONTROLLER_BUTTON_A ||
                   b==SDL_CONTROLLER_BUTTON_B || b==SDL_CONTROLLER_BUTTON_X)confirmed=1;
            }
            if(e.type==SDL_KEYDOWN && !e.key.repeat){
                SDL_Scancode k=e.key.keysym.scancode;
                if(k==SDL_SCANCODE_ESCAPE)continue;
                if(k==keys[4])delta=-1;
                if(k==keys[5])delta=1;
                if(k==keys[3] || k==keys[1] || k==keys[8] || k==SDL_SCANCODE_SPACE)confirmed=1;
                if(k==SDL_SCANCODE_F3)toggle_display();
                if(k==SDL_SCANCODE_F11)
                    SDL_SetWindowFullscreen(window,(SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN)?0:SDL_WINDOW_FULLSCREEN_DESKTOP);
            }
            if(e.type==SDL_MOUSEMOTION && !mouse_active){
                int gx,gy;
                SDL_GetGlobalMouseState(&gx,&gy);
                if(initial_x==gx && initial_y==gy)continue;
                mouse_active=1;
            }
            if(e.type==SDL_MOUSEMOTION || (e.type==SDL_MOUSEBUTTONDOWN && e.button.button==SDL_BUTTON_LEFT)){
                px=e.type==SDL_MOUSEMOTION?e.motion.x:e.button.x;
                py=e.type==SDL_MOUSEMOTION?e.motion.y:e.button.y;
                show_pointer=1;
                int row=language_hit(px,py);
                if(installed(row)){
                    selected=row;
                    if(e.type==SDL_MOUSEBUTTONDOWN)confirmed=1;
                }
            }
            if(e.type==SDL_MOUSEWHEEL && e.wheel.y)delta=e.wheel.y>0?-1:1;
            if(e.type==SDL_WINDOWEVENT && e.window.event==SDL_WINDOWEVENT_LEAVE)show_pointer=0;
#endif
            if(confirmed){while(SDL_PollEvent(&e)){if(e.type==SDL_QUIT)return 0;}break;}
        }
        if(delta){selected=next_language(selected,delta);show_pointer=0;}
        if(confirmed || selected!=previous)menu_sound(confirmed);
        memset(pixels,0,sizeof pixels);
        lettering(pixels,"LANGUAGE",96,55,0);
        for(int i=0;i<3;i++)if(installed(i))lettering(pixels,names[i],96,language_y(i),i==selected);
#ifndef __SWITCH__
        draw_menu_pointer((MenuPointer){px,py,show_pointer});
#endif
        present_picture(r,texture,panels,beam,mask,pixels);
#ifndef __SWITCH__
        if(lang_test>=0 && tick<MODE_COUNT){
            if((int)display_mode!=tick)Die("Selector display mode mismatch");
            capture_selector(r,selected);
        }
#endif
        SDL_RenderPresent(r);
        SDL_Delay(16);
    }
    if(lang_test>=0 && selected!=lang_test)Die("Wrong language selected");
    language=selected;
    atomic_save(pref,codes[selected],2);
#ifndef __SWITCH__
    if(!help_pages(r,texture,panels,beam,mask,(MenuPointer){px,py,show_pointer}))return 0;
#endif
    memset(pixels,0,sizeof pixels);
    return 1;
}




