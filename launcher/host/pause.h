// Windows host UI. No guest frames run in this loop.

static unsigned char last_prefs[4]={1,100,0,0};
static int fullscreen(void){return !!(SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN);}
static void flip_full(void){
    if(SDL_SetWindowFullscreen(window,fullscreen()?0:SDL_WINDOW_FULLSCREEN_DESKTOP))
        fprintf(stderr,"%s\n",SDL_GetError());
}
static void save_prefs(void){
    unsigned char cfg[]={1,volume,display_mode,fullscreen()};
    if(prefs_enabled && memcmp(cfg,last_prefs,4) && atomic_save("settings.cfg",cfg,4))
        memcpy(last_prefs,cfg,4);
}
static void read_prefs(void){
    prefs_enabled=1;
    FILE *f=open_local("settings.cfg","rb");
    if(!f)return;
    unsigned char cfg[4];
    int ok=fread(cfg,1,4,f)==4 && fgetc(f)==EOF && !ferror(f);
    fclose(f);
    if(!ok||cfg[0]!=1||cfg[1]>100||cfg[2]>=MODE_COUNT||cfg[3]>1)return;
    memcpy(last_prefs,cfg,4);
    volume=cfg[1];
    while(display_mode!=cfg[2])toggle_display();
    if(fullscreen()!=cfg[3])flip_full();
}
static void master_pcm(int16_t *p,int n,int level){
    if(level<100)for(int j=0;j<n;j++)p[j]=(int16_t)((int)p[j]*level/100);
}
static const int option_y[]={51,102,136,181};
static void draw_pause(int settings,int row){
    static const char *names[]={"RESUME","SETTINGS","MAIN MENU","QUIT GAME"};
    static const char *filters[]={"OFF","CRT","CRT MONITOR"};
    memset(pixels,0,sizeof pixels);
    if(!settings){
        label(104,24,"PAUSED",0);
        for(int j=0;j<4;j++)label(92,64+31*j,names[j],j==row);
        return;
    }
    label(96,15,"SETTINGS",0);
    label(20,51,"VOLUME",row==0);
    char value[8];
    snprintf(value,sizeof value,"%d%%",volume);
    label(236-8*(int)strlen(value),51,value,row==0);
    stroke(27,80,229,80,edge);
    int end=27+(202*volume+50)/100;
    stroke(27,80,end,80,row==0?gold:paper);
    for(int x=end-2;x<=end+2;x++)stroke(x,75,x,85,row==0?gold:paper);
    const char *v=fullscreen()?"FULLSCREEN":"WINDOWED",*filter=filters[display_mode];
    label(20,102,"DISPLAY",row==1);label(236-8*(int)strlen(v),102,v,row==1);
    label(20,136,"SCREEN FILTER",row==2);
    label(236-8*(int)strlen(filter),136,filter,row==2);
    label(112,181,"BACK",row==3);
}
static int ui_hit(int settings,int x,int y){
    if(settings){
        if(x<12||x>244)return -1;
        if(y>=46&&y<=91)return 0;
        for(int j=1;j<4;j++)if(y>=option_y[j]-5&&y<option_y[j]+22)return j;
    }else if(x>=68&&x<181&&y>=60&&y<184)return (y-60)/31;
    return -1;
}
static int ui_busy(void){
    const Uint8 *k=SDL_GetKeyboardState(NULL);
    if(help_held()||k[SDL_SCANCODE_ESCAPE]||k[SDL_SCANCODE_BACKSPACE]||SDL_GetMouseState(NULL,NULL))return 1;
    for(int i=0;i<12;i++)if(k[keys[i]])return 1;
    return 0;
}
static void ui_capture(SDL_Renderer *r,const char *prefix){
    int w,h;SDL_GetRendererOutputSize(r,&w,&h);
    SDL_Surface *s=SDL_CreateRGBSurfaceWithFormat(0,w,h,32,SDL_PIXELFORMAT_RGB888);
    char path[80];snprintf(path,sizeof path,"%s-%d.bmp",prefix,display_mode);
    if(s&&!SDL_RenderReadPixels(r,NULL,s->format->format,s->pixels,s->pitch))SDL_SaveBMP(s,path);
    SDL_FreeSurface(s);
}
static void pad_command(int b,int *nav,int *step,int *accept,int *back){
    *nav=(b==SDL_CONTROLLER_BUTTON_DPAD_DOWN)-(b==SDL_CONTROLLER_BUTTON_DPAD_UP);
    *step=(b==SDL_CONTROLLER_BUTTON_DPAD_RIGHT)-(b==SDL_CONTROLLER_BUTTON_DPAD_LEFT);
    *accept=b==SDL_CONTROLLER_BUTTON_A||b==SDL_CONTROLLER_BUTTON_X;
    *back=b==SDL_CONTROLLER_BUTTON_B||b==SDL_CONTROLLER_BUTTON_BACK;
}
enum {UI_RESUME=1,UI_TITLE,UI_QUIT};
static int pause_menu(SDL_Renderer *r,SDL_Texture *tex,SDL_Texture *panel,SDL_Texture *beam,
                      SDL_Texture **mask,SDL_AudioDeviceID audio){
    static uint32_t frozen[256*240];
    memcpy(frozen,pixels,sizeof frozen);
    SDL_Rect aperture=source;
    int playing=audio && SDL_GetAudioDeviceStatus(audio)==SDL_AUDIO_PLAYING;
    if(audio)SDL_PauseAudioDevice(audio,1);
    int prior=volume;
    size_t before_n=0;
    unsigned char *before=pause_probe?snapshot(&before_n):NULL;
    source=full_frame;
    int row=0,settings=0,done=0,drag=0,dirty=1;
    MenuPointer pointer={0};
    int highlight=0;
    while(!done || (done!=UI_QUIT && ui_busy())){
        SDL_Event e;
        while(SDL_PollEvent(&e)){
            if(e.type==SDL_QUIT){done=UI_QUIT;break;}
            if(e.type==SDL_WINDOWEVENT&&e.window.event==SDL_WINDOWEVENT_LEAVE){
                pointer.visible=0;drag=0;
            }
            if(e.type==SDL_CONTROLLERDEVICEADDED||e.type==SDL_CONTROLLERDEVICEREMOVED)connect_controller();
            if(done)continue;
            int old_level=volume,old_filter=display_mode,old_full=fullscreen();
            int accept=0,back=0,step=0,nav=0;
            if(e.type==SDL_KEYDOWN){
                SDL_Scancode k=e.key.keysym.scancode;
                if(k==SDL_SCANCODE_LEFT||k==SDL_SCANCODE_RIGHT){
                    if(!e.key.repeat||(settings&&row==0))step=k==SDL_SCANCODE_LEFT?-1:1;
                }else if(!e.key.repeat){
                    if(k==SDL_SCANCODE_UP||k==SDL_SCANCODE_DOWN)nav=k==SDL_SCANCODE_UP?-1:1;
                    if(k==SDL_SCANCODE_ESCAPE||k==SDL_SCANCODE_BACKSPACE)back=1;
                    if(k==SDL_SCANCODE_RETURN||k==SDL_SCANCODE_SPACE||k==SDL_SCANCODE_A)accept=1;
                    if(k==SDL_SCANCODE_F3)toggle_display();
                    if(k==SDL_SCANCODE_F11)flip_full();
                }
            }else if(e.type==SDL_CONTROLLERBUTTONDOWN){
                if(e.cbutton.button==SDL_CONTROLLER_BUTTON_START){menu_sound(1);done=UI_RESUME;continue;}
                pad_command(e.cbutton.button,&nav,&step,&accept,&back);
            }else if(e.type==SDL_MOUSEWHEEL){
                int d=(e.wheel.y>0)-(e.wheel.y<0);
                if(settings&&row==0)step=d;else nav=-d;
            }else if(e.type==SDL_MOUSEBUTTONUP || (e.type==SDL_WINDOWEVENT&&e.window.event==SDL_WINDOWEVENT_FOCUS_LOST)){
                drag=0;
            }else if(e.type==SDL_MOUSEMOTION||e.type==SDL_MOUSEBUTTONDOWN){
                int click=e.type==SDL_MOUSEBUTTONDOWN;
                if(pause_probe&&click)printf("pointer %d %d button=%d clicks=%d\n",e.button.x,e.button.y,e.button.button,e.button.clicks);
                follow_pointer(&pointer,e);int px,py;
                back=click&&e.button.button==SDL_BUTTON_RIGHT;
                if(menu_point(pointer,&px,&py)){
                    int hit=ui_hit(settings,px,py);
                    if(hit>=0&&!drag)row=hit;
                    if(click&&e.button.button==SDL_BUTTON_LEFT&&hit>=0){
                        if(settings&&row==0)drag=1;
                        else if(e.button.clicks<=1)accept=1;
                    }
                    if(drag)volume=SDL_clamp(((px-27)*100+101)/202,0,100);
                }
            }else continue;
            dirty=1;
            if(nav||step||e.type==SDL_KEYDOWN||e.type==SDL_CONTROLLERBUTTONDOWN){
                pointer.visible=0;drag=0;
            }
            if(nav)row=(row+nav+4)%4;
            if(back||(settings&&row==3&&accept)){
                if(settings){settings=0;row=1;drag=0;}
                else done=UI_RESUME;
            }else if(settings){
                if(row==0&&step)volume=SDL_clamp(volume+5*step,0,100);
                if(row==1&&(step||accept))flip_full();
                if(row==2&&(step||accept)){toggle_display();if(step<0)toggle_display();}
            }else if(accept){
                if(row==1){settings=1;row=0;}
                else done=row==0?UI_RESUME:row==2?UI_TITLE:UI_QUIT;
            }
            if(accept||back){
                menu_sound(1);
                highlight=row;
            }else if(volume!=old_level||display_mode!=old_filter||fullscreen()!=old_full){
                menu_sound(0);
                highlight=row;
            }
        }
        int x,y,active=row;
        if(pointer.visible&&!drag){
            active=menu_point(pointer,&x,&y)?ui_hit(settings,x,y):-1;
            if(active>=0)row=active;
        }
        if(!done && active>=0 && active!=highlight)menu_sound(0);
        highlight=active;
        draw_pause(settings,active);
        draw_menu_pointer(pointer);
        present_picture(r,tex,panel,beam,mask,pixels);
        if(pause_probe&&dirty){
            printf("UI %d row=%d volume=%d display=%d filter=%d done=%d\n",settings,row,volume,fullscreen(),display_mode,done);
            fflush(stdout);
            if(!done)ui_capture(r,settings?"settings":row==0?"pause":"pause-select");
            dirty=0;
        }
        SDL_RenderPresent(r);
        SDL_Delay(12);
    }
    source=aperture;
    memcpy(pixels,frozen,sizeof frozen);
    if(before){
        size_t n;unsigned char *after=snapshot(&n);
        if(!after||n!=before_n||memcmp(before,after,n+PREFIX+CHECKSUM))Die("Pause state changed");
        free(before);free(after);puts("Pause snapshot unchanged");fflush(stdout);
    }
    save_prefs();
    if(audio){
        if(prior!=volume||done!=UI_RESUME){SDL_PauseAudioDevice(audio,1);SDL_ClearQueuedAudio(audio);}
        else if(playing)SDL_PauseAudioDevice(audio,0);
    }
    return done;
}
// Re-enter the original title with the live cartridge RAM, never a disk quick slot.
static unsigned char *power_on;
static size_t power_size;
static int return_title(void){
    if(!power_on||g_sram_size!=sizeof previous_save)return 0;
    uint8_t battery[sizeof previous_save];
    memcpy(battery,g_sram,sizeof battery);
    size_t n;unsigned char *rollback=snapshot(&n);
    if(!rollback)return 0;
    int ok=RtlLoadSnapshotFromMemory(power_on+PREFIX,power_size);
    uint32_t carry=0;
    if(ok){
        memcpy(g_sram,battery,sizeof battery);
        for(int frame=2;frame<=1620;frame++){
            int intro=(frame>1200&&frame<=1210)||(frame>1500&&frame<=1510);
            RtlRunFrame(intro?8:0);
            PpuBeginDrawing(g_ppu,(uint8_t*)pixels,1024,1);
            GameDrawPpuFrame();
            int16_t scratch[1600];
            RtlRenderAudio(scratch,ct_audio_frames(&carry),2);
            if(!(frame%64)){
                SDL_PumpEvents();
                SDL_FlushEvents(SDL_KEYDOWN,SDL_KEYUP);
                SDL_FlushEvents(SDL_MOUSEMOTION,SDL_MOUSEWHEEL);
                SDL_FlushEvents(SDL_CONTROLLERBUTTONDOWN,SDL_CONTROLLERBUTTONUP);
            }
        }
        ok=menu_row()>=0;
    }
    if(!ok&&!RtlLoadSnapshotFromMemory(rollback+PREFIX,n))Die("Title recovery failed");
    memcpy(g_sram,battery,sizeof battery);
    free(rollback);
    if(ok){source=full_frame;release_mouse();pause_requested=in_game=0;notice=NULL;}
    printf("Title restored=%d row=%d\n",ok,menu_row());fflush(stdout);
    return ok;
}


