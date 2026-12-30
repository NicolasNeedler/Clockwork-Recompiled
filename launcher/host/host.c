#include "game_rtl.h"
#include "common_rtl.h"
#include "cpu_state.h"
#include "snes/ppu.h"
#include "sha256.h"
#include <stdio.h>
#include <stdlib.h>
#include "platform.h"
#include "bezel.h"
#include "snes/interp_bridge.h"

static unsigned hits;
static void entry(uint32_t pc,int m,int x){
    if(!hits++) printf("AOT %06x\n",pc);
}
static unsigned char rom[3276800];
static uint32_t pixels[256*240];

static void digest(const void *p,size_t size){
    uint8_t h[32];
    sha256_compute(p,size,h);
    for(int i=0;i<6;i++) printf("%02x",h[i]);
    putchar(' ');
}
static void checkpoint(int frame){
    printf("%d %06x ",frame,g_interp816_cur_pc);
    digest(g_ram,256);
    digest(g_ppu->vram,4096);
    digest(g_ppu->cgram,512);
    digest(pixels,1024*224);
    printf("AOT=%u\n",hits);
    fflush(stdout);
#ifndef __SWITCH__
    char path[80];
    snprintf(path,sizeof path,"build/frame-%04d.bmp",frame);
    SDL_Surface *s=SDL_CreateRGBSurfaceWithFormatFrom(pixels,256,224,32,1024,SDL_PIXELFORMAT_RGB888);
    if(!s || SDL_SaveBMP(s,path)) Die(SDL_GetError());
    SDL_FreeSurface(s);
#endif
}
#ifdef __SWITCH__
#include <switch.h>
static PadState pad;
static const u64 keys[]={HidNpadButton_B,HidNpadButton_Y,HidNpadButton_Minus,
    HidNpadButton_Plus,HidNpadButton_Up,HidNpadButton_Down,HidNpadButton_Left,
    HidNpadButton_Right,HidNpadButton_A,HidNpadButton_X,HidNpadButton_L,HidNpadButton_R};
#else
static const SDL_Scancode keys[]={SDL_SCANCODE_Z,SDL_SCANCODE_A,SDL_SCANCODE_RSHIFT,
    SDL_SCANCODE_RETURN,SDL_SCANCODE_UP,SDL_SCANCODE_DOWN,SDL_SCANCODE_LEFT,
    SDL_SCANCODE_RIGHT,SDL_SCANCODE_X,SDL_SCANCODE_S,SDL_SCANCODE_Q,SDL_SCANCODE_W};
#endif
// Keep the PPU surface and input coordinates in SNES units.

static SDL_Window *window;
#include "audio_clock.h"
#include "mouse.h"
#include "screen_test.h"
static void toggle_display(void){
    static const char *titles[MODE_COUNT]={
        "Clockwork Recompiled | Clean","Clockwork Recompiled | CRT","Clockwork Recompiled | CRT Monitor"
    };
    display_mode=(display_mode+1)%MODE_COUNT;
    SDL_SetWindowTitle(window,titles[display_mode]);
}
#include "menu_audio.h"
#include "language.h"
#include "quick.h"
#include "pause.h"
#ifdef CT_AUDIT
#include "audit.h"
#endif
#ifndef __SWITCH__

#endif
static int controls(int replay){
#ifndef __SWITCH__
    // Track gameplay in both F2 modes. Leave Start to the title and native unpause.
    if(room_cursor())in_game=1;
    else if(g_ram[0x181]==0x34)in_game=pause_requested=0;
    int pad_menu=!replay && in_game && !paused();
#endif
    SDL_Event e;
    while(SDL_PollEvent(&e)){
        if(e.type==SDL_QUIT) return -1;
        if(e.type==SDL_KEYDOWN && !e.key.repeat && (!replay || (quick_test && !e.key.windowID))){
            if(e.key.keysym.scancode==SDL_SCANCODE_F5)quick_request=1;
            if(e.key.keysym.scancode==SDL_SCANCODE_F6)quick_request=2;
        }
#ifndef __SWITCH__
        // Scripted SDL events use windowID 0. Keep live mouse/keyboard
        // messages out of replay runs while still allowing quit and Escape.
        if(replay && e.common.type>=SDL_WINDOWEVENT && e.common.type<=SDL_MOUSEWHEEL &&
           e.window.windowID!=0) continue;
        if(e.type==SDL_CONTROLLERDEVICEADDED || e.type==SDL_CONTROLLERDEVICEREMOVED)connect_controller();
        if(pad_menu && e.type==SDL_CONTROLLERBUTTONDOWN &&
           e.cbutton.button==SDL_CONTROLLER_BUTTON_START)return -2;
        if(!keyboard_mode) mouse_event(e);
        if(e.type==SDL_KEYDOWN && !e.key.repeat){
            if(!replay && e.key.keysym.scancode==SDL_SCANCODE_ESCAPE)return -2;
            if(e.key.keysym.scancode==SDL_SCANCODE_F2){
                release_mouse();
                keyboard_mode=!keyboard_mode;
            }
            if(e.key.keysym.scancode==SDL_SCANCODE_F3) toggle_display();
            if(e.key.keysym.scancode==SDL_SCANCODE_F11){
                int full=SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN;
                if(SDL_SetWindowFullscreen(window,full?0:SDL_WINDOW_FULLSCREEN_DESKTOP))
                    fprintf(stderr,"%s\n",SDL_GetError());
            }
        }
#endif
    }
    int word=0;
#ifdef __SWITCH__
    if(!appletMainLoop()) return -1;
    padUpdate(&pad);
    if(padGetButtonsDown(&pad)&HidNpadButton_StickL) toggle_display();
    u64 b=padGetButtons(&pad);
    if((b&HidNpadButton_Plus)&&(b&HidNpadButton_Minus)) return -1;
    for(int i=0;i<12;i++) if(b&keys[i]) word|=1<<i;
#else
    const Uint8 *b=SDL_GetKeyboardState(NULL);

    if(!replay)word=controller_word();
    if(pad_menu)word&=~PAUSE_GAME;
    if(!keyboard_mode) return word|mouse_controls();
    for(int i=0;i<12;i++) if(b[keys[i]]) word|=1<<i;
#endif
    return word;
}
#ifndef __SWITCH__
static int trace_language,trace_frame;
static void language_pc(uint32_t pc,int m,int x){
    if(pc==0xf00df0 || pc==0x818024 || pc==0xf00ed0 || pc==0xf00e21)
        printf("pc=%06x frame=%d id=%02x%02x source=%02x%02x%02x dest=%02x%02x\n",
            pc,trace_frame,g_ram[99],g_ram[98],g_ram[112],g_ram[111],g_ram[110],g_ram[107],g_ram[106]);
}
static void trace_tiles(int n){
    char path[80];
    snprintf(path,sizeof path,"build/%s-%d.vram",codes[language],n);
    FILE *f=fopen(path,"wb");
    if(!f)Die("VRAM log");
    fwrite(g_ppu->vram,1,65536,f);
    fclose(f);
    printf("VRAM frame=%d maps=%04x,%04x,%04x chr=%04x,%04x,%04x\n",n,
        PPU_bgTilemapAdr(g_ppu,0),PPU_bgTilemapAdr(g_ppu,1),PPU_bgTilemapAdr(g_ppu,2),
        PPU_bgTileAdr(g_ppu,0),PPU_bgTileAdr(g_ppu,1),PPU_bgTileAdr(g_ppu,2));
}
#endif
int main(int argc,char **argv){
    int prepare=argc==2 && !strcmp(argv[1],"--prepare");
    int test=argc>1 && !strcmp(argv[1],"--test");
#ifdef __SWITCH__
    const int video_test=0, mouse_test=0;
#else
#ifdef CT_AUDIT
    if(argc==4 && !strcmp(argv[1],"--audit")){
        language=lang_index(argv[3]);
        if(language<0)return 2;
        qa_init(argv[2]);
        test=1;
    }
#endif
    if(argc==3 && !strcmp(argv[1],"--trace-language")){
        trace_language=test=1;
        language=lang_index(argv[2]);
        if(language<0)return 2;
    }
    if(argc>=3 && !strcmp(argv[1],"--screen-test")){
        if(argc==4)language=lang_index(argv[3]);
        if(language<0)return 2;
        route=atoi(argv[2]);
        if(route<1 || route>4)return 2;
        test=1;
    }
    if(argc==3 && !strcmp(argv[1],"--language-test")){
        lang_test=lang_index(argv[2]);
        if(lang_test<0)return 2;
    }
    if(argc==3 && (!strcmp(argv[1],"--quick-test") || !strcmp(argv[1],"--reload-test"))){
        language=lang_index(argv[2]);
        if(language<0)return 2;
        quick_test=!strcmp(argv[1],"--quick-test")?1:2;
    }
    int object_test=argc>1 && !strcmp(argv[1],"--object-test");
    int mouse_test=object_test || (argc>1 && !strcmp(argv[1],"--mouse-test"));
    if(mouse_test && argc==3){
        language=lang_index(argv[2]);
        if(language<0)return 2;
    }
    int video_test=argc>1 && !strcmp(argv[1],"--video-test");
#endif
    if(prepare)test=1;
    if(!installed(language)||(lang_test>=0&&!installed(lang_test)))return 2;
    int queue_test=argc==2 && !strcmp(argv[1],"--queue-test"); int demo=queue_test || (argc>1 && !strcmp(argv[1],"--demo"));
    #ifdef __SWITCH__
    FILE *boot=fopen("sdmc:/switch/ClockTowerFixed/boot.log","w");
    if(boot){fprintf(boot,"Starting Clock Tower prototype\n"); fflush(boot);}
    #endif
    SDL_SetMainReady();
    if(SDL_Init(test?0:SDL_INIT_VIDEO)) Die(SDL_GetError());
    if(!(apu=SDL_CreateMutex())) Die(SDL_GetError());
    data_folder();
    int interactive=!quick_test && !test && !demo && !video_test && !mouse_test;
#ifndef __SWITCH__
    if(interactive && !SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER))connect_controller();
#endif
    SDL_Renderer *r=NULL;
    SDL_Texture *texture=NULL,*panels=NULL,*beam_texture=NULL,*mask=NULL;
    SDL_AudioDeviceID audio=0;
    if(!test){
#ifdef __SWITCH__
        padConfigureInput(1,HidNpadStyleSet_NpadStandard);
        padInitializeDefault(&pad);
#endif
        if(SDL_CreateWindowAndRenderer(1280,720,SDL_WINDOW_RESIZABLE,&window,&r)) Die(SDL_GetError());
#ifndef __SWITCH__
        make_arrow();
        // SDL hides the OS arrow only in our client area. Keep it hidden
        // through focus changes, input switches and guest cursor animation.
        if(SDL_ShowCursor(SDL_DISABLE)<0) Die(SDL_GetError());
#endif
        SDL_SetWindowTitle(window,"Clockwork Recompiled | Clean");
        if(SDL_RenderSetLogicalSize(r,1280,720)) Die(SDL_GetError());
        panels=make_panels(r);
        beam_texture=make_beam_texture(r);
        texture=SDL_CreateTexture(r,SDL_PIXELFORMAT_RGB888,SDL_TEXTUREACCESS_STREAMING,256,224);
        if(!texture) Die(SDL_GetError());
        SDL_AudioSpec want={.freq=48000,.format=AUDIO_S16SYS,.channels=2,.samples=1024};
        if(!SDL_InitSubSystem(SDL_INIT_AUDIO)) audio=SDL_OpenAudioDevice(NULL,0,&want,NULL,0);
        if(audio){printf("SDL audio 48000 Hz stereo\n"); SDL_PauseAudioDevice(audio,0);}
        else fprintf(stderr,"Audio unavailable: %s\n",SDL_GetError());
    }
    if(interactive && lang_test<0){
        pause_probe=SDL_getenv("CT_PAUSE_PROBE")!=NULL;
        read_prefs();
        if(audio){
            SDL_AudioSpec ui={.freq=48000,.format=AUDIO_S16SYS,.channels=2};
            menu_open(ui);
        }
    }
    if(interactive && !choose_language(r,texture,panels,beam_texture,&mask)){
        SDL_Quit();
        return 0;
    }
    if(quick_test){load_image(PRIMARY);prepare_font();}
    save_prefs();
    load_image(language);
    const SnesProgramModule *module=snes_program_module_find(ids[language]);
    register_game();
    snes_program_module_select(module);
    if(!SnesInit(rom,module->rom_size) || snes_program_module_active()!=module)Die("SnesInit");
    g_interp_bridge_bounce_hook=entry;
#ifndef __SWITCH__
    if(trace_language)g_interp_bridge_pc_hook=language_pc;
#endif
    if(interactive && lang_test<0)load_save();
    printf("Language selected=%s module=%s bytes=%u sram=%d\n",codes[language],module->id,module->rom_size,g_sram_size);
    fflush(stdout);
    if(queue_test){if(!audio)Die("device missing");SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER);printf("Backend=%s joysticks=%d\n",SDL_GetCurrentAudioDriver(),SDL_NumJoysticks());}RtlSetAudioOutputRate(48000);
    uint32_t audio_carry=0;
    double start=SDL_GetTicks64();
    int first_frame=1;
#ifdef CT_AUDIT
    if(auditing && qa_first){
        qa_cache(1,qa_first);
        first_frame=qa_first+1;
    }
#endif
    for(int i=first_frame;;i++){
#ifndef __SWITCH__
        if(mouse_test){
            if(object_test && i>=2000){
                if(i>=2050 && i<2080){
                    SDL_Event move={.type=SDL_MOUSEMOTION};
                    move.motion.x=200+4*((i-2050)/3);
                    move.motion.y=320;
                    SDL_PushEvent(&move);
                }
                if(i==2090 || i==2095){
                    SDL_Event move={.type=SDL_MOUSEMOTION};
                    move.motion.x=i==2090?640:80;
                    move.motion.y=i==2090?630:310;
                    SDL_PushEvent(&move);
                }
                if(i==2110 || i==2130 || i==2150 || i==2520){
                    SDL_Event move={.type=SDL_MOUSEMOTION};
                    move.motion.x=(i==2110 || i==2150)?252:810;
                    move.motion.y=(i==2110 || i==2150)?363:320;
                    SDL_PushEvent(&move);
                }
                if(i==2170 || i==2180 || i==2182 || i==2183){
                    SDL_Event press={.type=(i==2170 || i==2182)?SDL_MOUSEBUTTONDOWN:SDL_MOUSEBUTTONUP};
                    press.button.button=SDL_BUTTON_LEFT;
                    press.button.x=252;
                    press.button.y=363;
                    SDL_PushEvent(&press);
                }
            }else{
                if(i==1580 || i==1588 || i==1594 || i==1600 || i==1610 || i==1611 || i==1612){
                    SDL_Event move={.type=SDL_MOUSEMOTION};
                    move.motion.x=445;
                    move.motion.y=i==1580 || i==1612?264:i==1588?334:
                                  i==1594 || i==1611?405:i==1600?476:195;
                    SDL_PushEvent(&move);
                }
                if(i==1604 || i==1608 || i==2210 || i==2212 || i==2214 || i==2216 || i==2218){
                    SDL_Event key={.type=SDL_KEYDOWN};
                    key.key.keysym.scancode=(i<2000 || i==2212 || i>=2216)?SDL_SCANCODE_F3:SDL_SCANCODE_F4;
                    SDL_PushEvent(&key);
                }
                if(i==2390 || i==2410 || i==2417 || i==2581 || i==2585 ||
                   i==2590 || i==2595 || i==2610 || i==2614 || i==2640 || i==2647){
                    SDL_Event e={.type=SDL_MOUSEBUTTONDOWN};
                    e.button.button=i==2390?SDL_BUTTON_MIDDLE:i==2610?SDL_BUTTON_RIGHT:SDL_BUTTON_LEFT;
                    e.button.x=i>=2640?420:960;e.button.y=i==2614?630:320;
                    SDL_PushEvent(&e);
                    e.type=SDL_MOUSEBUTTONUP;
                    SDL_PushEvent(&e);
                }
                if(i==2540){
                    SDL_Event e={.type=SDL_MOUSEWHEEL};
                    e.wheel.y=-2;
                    SDL_PushEvent(&e);
                }
                int click=i==1201 || i==1501 || i==1620 || i==2220 || i==2370;
                int up=i==1210 || i==1510 || i==1626 || i==2226 || i==2373;
                if(click || up){
                    SDL_Event e={.type=click?SDL_MOUSEBUTTONDOWN:SDL_MOUSEBUTTONUP};
                    e.button.button=i>=2370?SDL_BUTTON_MIDDLE:SDL_BUTTON_LEFT;
                    e.button.x=i<2000?445:810;
                    e.button.y=i<2000?264:320;
                    SDL_PushEvent(&e);
                }
            }
        }
        if(quick_test && (quick_test==1?(i==2150 || i==2330):i==100)){
            SDL_Event e={.type=SDL_KEYDOWN};
            e.key.keysym.scancode=i==2150?SDL_SCANCODE_F5:SDL_SCANCODE_F6;
            SDL_PushEvent(&e);
        }
#endif
        int word=test || lang_test>=0 || (prefs_enabled && i==1)?0:controls(mouse_test || quick_test);
        if(word==-2 && prefs_enabled){
            quick_request=0;
            int decision=pause_menu(r,texture,panels,beam_texture,&mask,audio);
            if(decision==UI_QUIT)break;
            if(decision==UI_TITLE){
                SDL_Rect old_source=source;
                source=full_frame;
                memset(pixels,0,sizeof pixels);
                label(92,103,"MAIN MENU",1);
                present_picture(r,texture,panels,beam_texture,&mask,pixels);
                SDL_RenderPresent(r);
                source=old_source;
                if(!return_title()){notice="MENU UNAVAILABLE";notice_end=SDL_GetTicks64()+1800;}
                else audio_carry=0;
            }
            // Drop host button pulses without cancelling an active run.
            memset(held,0,sizeof held);
            pulse_frames=click_pending=panic_presses=item_hold=items=burst=moved=0;
            start=SDL_GetTicks64();
            --i;
            continue;
        }
        if(prefs_enabled)save_prefs();
        if(quick_request && word>=0){
            int load=quick_request==2;
            quick_request=0;
            notice=quick_action(load,audio);
            notice_end=SDL_GetTicks64()+1400;
            printf("Quick %s %s CRT=%d\n",codes[language],notice,display_mode);
            fflush(stdout);
            if(quick_test && (!quick_ok || display_mode!=CLEAN))Die("Quick action failed");
            if(load && quick_ok){word=0;start=SDL_GetTicks64();}
        }
        if(quick_test==1){
            if((i>1200 && i<=1210)||(i>1500 && i<=1510)||(i>1680 && i<=1690))word=8;
            if(i>1580 && i<=1590)word=32;
            if(i>=2110 && i<=2112)word=2048;
        }
        if(word<0) break;
        if(test || demo || video_test || lang_test>=0) word=((i>1200 && i<=1210)||(i>1500 && i<=1510)||(i>1680 && i<=1690))?8:0;
#ifndef __SWITCH__
#ifdef CT_AUDIT
        if(auditing)word=qa_word(i,word);
#endif
        trace_frame=i;
        if(route)word=route_input(i,word);
        static int previous_start;
        if(room_cursor() && (word&PAUSE_GAME) && !previous_start)pause_requested^=1;
        previous_start=word&PAUSE_GAME;
#endif
        if(prepare && i>=1540){
            word=(i==1550||i==1580||i==1650)?32:i==1690?128:0;
        }
        RtlRunFrame(word);
        PpuBeginDrawing(g_ppu,(uint8_t*)pixels,1024,1);
#ifndef __SWITCH__
        uint16_t original_xy=g_ppu->oam[0];
        uint16_t drawn_xy=test||demo||video_test?original_xy:cursor_position(original_xy);
        g_ppu->oam[0]=drawn_xy;
#endif
#ifndef __SWITCH__
        if(route)snes_beam_frame_driver_draw_ppu_frame_observed(check_layers,&i);
        else
#endif
            GameDrawPpuFrame();
#ifndef __SWITCH__
        static unsigned reported_scroll_errors;
        if(ct_scroll_errors!=reported_scroll_errors){
            fprintf(stderr,"BG scroll mismatch at frame %d, total %u\n",i,ct_scroll_errors);
            reported_scroll_errors=ct_scroll_errors;
        }
        if(drawn_xy!=original_xy)g_ppu->oam[0]=original_xy;
#endif
        #ifdef __SWITCH__
        if(boot && (i==1 || i==60 || i==600 || i==1800)){
            fprintf(boot,"frame=%d AOT=%u audio=%d ticks=%llu\n",i,hits,!!audio,(unsigned long long)SDL_GetTicks64());
            fflush(boot);
        }
        #endif
        int16_t pcm[1600];
        int sample_count=799;
#ifndef __SWITCH__
        sample_count=ct_audio_frames(&audio_carry);
#endif
        RtlRenderAudio(pcm,sample_count,2);
        if(prepare){
            // Two isolated title interactions, no SRAM or game saves.
            if(i==1640 && menu_row()!=3)Die("Unexpected initial selection");
            if(i==1680 && menu_row()!=4)Die("Expected audio option");
            if((i>=1650 && i<1670)||(i>=1690 && i<1710)){
                int nav=i<1690;
                int *size=nav?&move_size:&option_size;
                int16_t *dest=nav?move_pcm:option_pcm;
                if(*size+sample_count*2>32000)Die("UI buffer");
                memcpy(dest+*size,pcm,sample_count*4);
                *size+=2*sample_count;
            }
            if(i==1710){
                for(int k=0;k<2;k++){
                    int16_t *a=k?option_pcm:move_pcm;
                    int first=0,last=k?option_size:move_size;
                    while(first<last && !a[first])first++;
                    while(last>first && !a[last-1])last--;
                    if(first==last)Die("No title sound");
                    first&=~1;last=(last+1)&~1;
                    printf("Local cue %d frames=%d\n",k,(last-first)/2);
                    if(!atomic_save(k?"option.local":"nav.local",a+first,2*(last-first)))Die("Cannot save menu sound");
                }
                return 0;
            }
            continue;
        }
        if(prefs_enabled && i==1)power_on=snapshot(&power_size);
        master_pcm(pcm,sample_count*2,volume);
        #ifdef __SWITCH__
        if(audio && SDL_GetQueuedAudioSize(audio)<16384) SDL_QueueAudio(audio,pcm,sample_count*4);
#else
        if(audio){
            static unsigned skip,fail,empty,peak;
            static unsigned long long total;
            unsigned q=SDL_GetQueuedAudioSize(audio);
            // Start with three video fields in reserve, including after F6.
            // Refill only when the device has consumed the entire queue.
            if(!q){
                if(i>120)empty++;
                SDL_PauseAudioDevice(audio,1);
            }
            if(q>peak)peak=q;
            if(q>=16384)skip++;
            else if(SDL_QueueAudio(audio,pcm,sample_count*4))fail++;
            else {
                total+=sample_count;
                if(q+sample_count*4>=9500 && SDL_GetAudioDeviceStatus(audio)==SDL_AUDIO_PAUSED)
                    SDL_PauseAudioDevice(audio,0);
            }
            if(queue_test && i%1200==0){
                printf("METER %d ticks=%llu skip=%u fail=%u empty=%u peak=%u total=%llu\n",i,(unsigned long long)SDL_GetTicks64(),skip,fail,empty,peak,total);
                fflush(stdout);
            }
        }
#endif
#ifndef __SWITCH__
#ifdef CT_AUDIT
        if(auditing){
            qa_frame(i,word);
            if(i==qa_last)break;
            continue;
        }
#endif
        if(trace_language){
            if(i==1620 || i==2400 || i==4320)trace_tiles(i);
            if(i==4320)break;
            continue;
        }
        if(route){
            const int ends[]={0,5450,4800,5600,6300};
            if(i==ends[route]){
                printf("route=%d frames=%d bathroom_samples=%d bad_scroll=%d\n",
                       route,i,bathroom_samples,bad_scroll);
                printf("split_pairs=%u mismatches=%u\n",ct_scroll_pairs,ct_scroll_errors);
                if(!ct_scroll_pairs || ct_scroll_errors || bad_scroll || (route==1 && bathroom_samples!=1902))Die("BG scroll regression");
                puts("Screen replay OK");
                break;
            }
            continue;
        }
#endif
        if(test || demo){
            if(!queue_test && (i%60==0 || i==1210 || i==1510 || i==1690)) checkpoint(i);
            if(i==(queue_test?12000:2400)) break;
        }
        if(test) continue;
        active_picture();
#ifndef __SWITCH__
        if(quick_test){
            int t=i-(quick_test==2?100:i>=2330?2330:2150);
            if(t>=0 && t<=90){
                if(!room_cursor())Die("Did not restore room");
                uint8_t hash[64];
                sha256_compute(g_ram,131072,hash);
                sha256_compute((const uint8_t*)pixels,256*224*4,hash+32);
                static FILE *expected;
                int record=quick_test==1 && i<2330;
                if(!t){
                    char path[80];
                    snprintf(path,sizeof path,"build/quick-%s.ref",codes[language]);
                    expected=fopen(path,record?"wb":"rb");
                    if(!expected)Die("Missing replay reference");
                }
                if(record)fwrite(hash,1,64,expected);
                else{
                    uint8_t ref[64];
                    if(fread(ref,1,64,expected)!=64 || memcmp(ref,hash,64)){
                        printf("Mismatch offset=%d RAM=%d pixels=%d\n",t,memcmp(ref,hash,32),memcmp(ref+32,hash+32,32));
                        Die("Replay mismatch");
                    }
                }
                if(t==90){
                    fclose(expected);
                    if(!record){puts("Quick replay OK 91 frames");break;}
                }
            }
        }
#endif
        const uint32_t *picture=presentation_pixels(mouse_test);
        if(notice && SDL_GetTicks64()<notice_end){
            static uint32_t overlay[256*224];
            memcpy(overlay,picture,sizeof overlay);
            show_notice(overlay);
            picture=overlay;
        }
        present_picture(r,texture,panels,beam_texture,&mask,picture);
        if(i%120==0)flush_save();
#ifndef __SWITCH__
        if(lang_test>=0){
            if(i==1620 || (i>=1920 && i%240==0)){
                char path[100];
                snprintf(path,sizeof path,"build/%s/host-%d.bmp",codes[language],i);
                SDL_Surface *s=SDL_CreateRGBSurfaceWithFormatFrom(pixels,256,224,32,1024,SDL_PIXELFORMAT_RGB888);
                if(!s || SDL_SaveBMP(s,path))Die(SDL_GetError());
                SDL_FreeSurface(s);
                printf("Frame %d menu=%d AOT=%u\n",i,menu_row(),hits);
                if(i==1620 && menu_row()!=0)Die("Menu not found");
            }
            if(i==4320){
                if(!hits || ct_scroll_errors)Die("Core failed");
                puts("Language test OK");
                break;
            }
            SDL_RenderPresent(r);
            continue;
        }
#endif
#ifndef __SWITCH__
        if(mouse_test && !object_test && i>=2370){
            static int runs,stops,cycles,panic_count,prev,start_x;
            static int timer,left_runs;
            if(i==2374)timer=g_ram[0x1cd2f];
            if(i==2388 && (!paused() || g_ram[0x1cd2f]!=timer))Die("Pause failed");
            if(i==2400 && (paused() || g_ram[0x1cd2f]==timer))Die("Resume failed");
            if(i==2410 || i==2640)start_x=camera_x()+g_ram[0x202];
            if(word && !prev){
                printf("Gesture %d input=%d actor=%d target=%d\n",i,word,camera_x()+g_ram[0x202],run_target);
                fflush(stdout);
                runs+=word==RUN_RIGHT;
                left_runs+=word==RUN_LEFT;
                stops+=word==STOP;

                panic_count+=word==PANIC;
            }
            if((word&ITEM) && (word&192) && !(prev&192))cycles++;
            prev=word;
            if(i==2550){
                int actor=camera_x()+g_ram[0x202];
                printf("Run start=%d finish=%d target=%d\n",start_x,actor,run_target);
                if(runs!=1 || stops!=1 || actor<=start_x+44 || abs(actor+8-run_target)>18)
                    Die("Run or braking failed");
            }
            if(i==2632){
                if(runs!=1 || stops!=2 || cycles!=3 || panic_count!=2)Die("Gesture regression");
            }
            if(i==2840){
                int actor=camera_x()+g_ram[0x202];
                printf("Left start=%d finish=%d target=%d\n",start_x,actor,run_target);
                if(left_runs!=1 || stops!=3 || actor>=start_x-44 || abs(actor+8-run_target)>18)
                    Die("Left run or braking failed");
                puts("Mouse gestures OK");
                break;
            }
        }
        if(mouse_test && SDL_ShowCursor(SDL_QUERY)!=SDL_DISABLE)
            Die("Unexpected OS cursor in game window");
        if(mouse_test && !object_test && i>=1580 && i<1620){
            if(word&8)Die("Hover confirmed a menu item");
            int expected=i==1587 || i==1593 || i==1619?1:i==1599?3:i==1607?4:-1;
            if(expected>=0){
                printf("Hover frame=%d row=%d expected=%d\n",i,menu_row(),expected);
                fflush(stdout);
                if(menu_row()!=expected)Die("Hover did not select the expected menu item");
            }
        }
        if(mouse_test && !object_test && i>=2200 && i<2220){
            static int idle_x,idle_y;
            if(i==2200){idle_x=g_ram[0xf30];idle_y=g_ram[0xf32];}
            if(g_ram[0xf30]!=idle_x || g_ram[0xf32]!=idle_y)
                Die("Display change moved the room cursor");
        }
        if(mouse_test && !object_test && i>=2210 && i<=2218 &&
           display_mode!=(i<2212 || i==2218?CRT_MONITOR:i<2216?CLEAN:CRT_FLAT))Die("Display toggle regression");
        if(object_test && i>=2050 && i<=2540){
            if(source.x!=1 || source.y!=7 || source.w!=239 || source.h!=201)
                Die("Unstable room viewport");
            if(i<2080 && (i-2050)%3==2){
                int tip=1+(mx-200)*239/880;
                printf("Edge %d tip=%d rendered=%d guest=%d tile=%x\n",
                       i,tip,drawn_xy&255,original_xy&255,g_ppu->oam[1]);
                fflush(stdout);
                if((drawn_xy&255)!=tip || g_ppu->oam[0]!=original_xy ||
                   pixels[(drawn_xy>>8)*256+tip]!=menu_arrow[0][0])
                    Die("Left edge cursor mismatch");
            }
        }
        if(object_test && (i==2090 || i==2095))
            printf("outside playfield xy=%d,%d visible=%d\n",mx,my,SDL_ShowCursor(SDL_QUERY));
        if(object_test && i>=2100){
            if(i>=2182 && i<=2202 && (word&(RUN_LEFT|RUN_RIGHT|ACTION)))Die("Repeated door click");
            if(i>=2110 && i<=2180 && (!room_cursor() || source.x!=1 || source.w!=239 || source.h!=201 || (word&8)))
                Die("Object hover changed controls or viewport");
            if((i==2125 || i==2165) && g_ram[0x180]!=0xec)
                Die("Door reticle missing");
            if((i==2148 || i==2540) && (g_ram[0x180]!=0xa0 || g_ram[0xf30]!=156))
                Die("Could not move away from object");
            if(i>=2171 && i<2180 && word!=2) Die("Wrong door action");
            if((i==2130 || i==2520) && g_ram[0xf30]!=156) Die("Pointer lag leaving door");
            if(i==2500 && (source.x!=1 || source.w!=239)) Die("Room edge regression");
            if(i==2500 && g_ram[0x202]>=42) Die("Door click did not move Jennifer");
            if(i==2125 || i==2148 || i==2171 || i==2500 || i==2540){
                printf("object %d tile=%02x xy=%d,%d pad=%d visible=%d actor=%d\n",
                  i,g_ram[0x180],g_ram[0xf30],g_ram[0xf32],word,SDL_ShowCursor(SDL_QUERY),g_ram[0x202]);
                fflush(stdout);
            }
            if(i==2540) break;
        }
        if((video_test && i>=1620) || (object_test && (i==2125 || i==2500)) || (mouse_test && !object_test &&
           (i==600 || i==1500 || i==1587 || i==1599 || i==1619 || i==1603 || i==1607 || i==1620 || i==1630 || i==2200 || i==2210 || i==2212 || i==2216 || i==2225 || i==2360 || i==2380))){
            if(mouse_test){
                if(i==1603 || i==1607){
                    if(picture==pixels || display_mode!=(i==1603?CLEAN:CRT_FLAT))Die("Menu pointer or CRT toggle missing");
                    printf("Menu arrow frame=%d CRT=%d\n",i,display_mode);
                }
                if(i==2200){
                    checkpoint(i);
                    int green=0;
                    for(int y=164;y<204;y++)for(int x=8;x<48;x++)
                        green+=pixels[y*256+x]==0xff00;
                    if(green>1200 || !room_cursor())Die("Quick Start portrait regression");
                }
                if(i==2360 && (g_ram[0x202]<=42 || g_ram[0xf30]<150))
                    Die("Mouse movement regression");
                printf("frame=%d menu=%d room=%d cursor=%d,%d actor=%d source=%dx%d paused=%d hits=%u\n",
                    i,menu_row(),room_cursor(),g_ram[0xf30],g_ram[0xf32],g_ram[0x202],source.w,source.h,paused(),hits);
                fflush(stdout);
            }
            SDL_Surface *shot=SDL_CreateRGBSurfaceWithFormat(0,1280,720,32,SDL_PIXELFORMAT_RGB888);
            char path[80];
            snprintf(path,sizeof path,mouse_test?"build/point-%d.bmp":"build/display-%d.bmp",mouse_test?i:display_mode);
            SDL_Rect area={0,0,1280,720};
            if(!shot || SDL_RenderReadPixels(r,&area,shot->format->format,shot->pixels,shot->pitch)
                || SDL_SaveBMP(shot,path)) Die(SDL_GetError());
            SDL_FreeSurface(shot);
            if(i==1622) break;
            if(mouse_test){SDL_RenderPresent(r);continue;}
            SDL_Event key={.type=SDL_KEYDOWN};
            key.key.keysym.scancode=SDL_SCANCODE_F3;
            if(SDL_PushEvent(&key)!=1) Die(SDL_GetError());
        }
#endif
        SDL_RenderPresent(r);
        if(video_test || mouse_test || quick_test) continue;
        #ifndef __SWITCH__
        start+=10000000.0/CT_RATE_X10000;
#else
        start+=1000.0/60.0988;
#endif
        double wait=start-SDL_GetTicks64();
        if(wait>0) SDL_Delay((Uint32)wait);
        if(wait < -100) start=SDL_GetTicks64();
    }
    #ifdef __SWITCH__
    if(boot){fprintf(boot,"Normal exit\n"); fclose(boot);}
    #endif
    flush_save();
#ifndef __SWITCH__
    free(power_on);
    if(controller)SDL_GameControllerClose(controller);
#endif
    menu_close();
    if(audio) SDL_CloseAudioDevice(audio);
    if(mask) SDL_DestroyTexture(mask);
    if(beam_texture) SDL_DestroyTexture(beam_texture);
    if(panels) SDL_DestroyTexture(panels);
    if(texture) SDL_DestroyTexture(texture);
    if(r) SDL_DestroyRenderer(r);
    if(window) SDL_DestroyWindow(window);
    SDL_DestroyMutex(apu);
    SDL_Quit();
#ifdef CT_AUDIT
    if(auditing && qa_first)return 0;
#endif
    return test && !hits;
}



