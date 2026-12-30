// RU ROM: the arrow morphs into seven frames of a targeting reticle.
// The controller stays live throughout that animation.
static int cursor_tile(unsigned tile){
    // Inventory pointers occupy the same OAM slot, in 16x16 tile pairs.
    return !(tile&1) && ((tile>=0xa0 && tile<=0xae) ||
                         (tile>=0xc0 && tile<=0xce) ||
                         (tile>=0xe0 && tile<=0xec));
}
static int room_cursor(void){
    return cursor_tile(g_ram[0x180]) && g_ram[0x181]==0x31 &&
           g_ram[0xf31]==0 && g_ram[0xf33]==0 &&
           g_ram[0xf30]<=223 && g_ram[0xf32]<=143;
}
static SDL_Rect source={0,0,256,224};
static const SDL_Rect full_frame={0,0,256,224};
static const SDL_Rect room_frame={1,7,239,201};
static void active_picture(void){
    // Room graphics use a fixed aperture. Animated objects in overscan and
    // transient loss of the pointer must never resize the scene.
    if(room_cursor())source=room_frame;
    else if(g_ram[0x181]==0x34 || (g_ram[0x180]==0 && g_ram[0x181]==0x36))
        source=full_frame; // Includes the returning clock animation before the title menu.
}
static int menu_row(void){
    if(g_ram[0x180]!=0x80 || g_ram[0x181]!=0x34) return -1;
    // ENDING LIST shares the title sprites and its gold heading is at
    // the same coordinates as GAME START. Only the menu has QUICK START.
    int letters=0;
    for(int y=73;y<87;y++)for(int x=32;x<120;x++)
        letters+=((pixels[y*256+x]>>8)&255)>32;
    if(letters<12)return -1;
    for(int j=0;j<5;j++){
        int gold=0;
        for(int y=49+24*j;y<63+24*j;y++)
            for(int x=32;x<128;x++){
                uint32_t c=pixels[y*256+x];
                int r=c>>16,g=(c>>8)&255,b=c&255;
                if(r>60 && r>g && 3*g>4*b) gold++;
            }
        if(gold>=12) return j;
    }
    return -1;
}
#ifndef __SWITCH__
static int mx,my,moved,pulse,pulse_frames,menu_goal=-1,delay,steps,confirm_menu;
static int menu_visible;
static int edge_dx,edge_dy;
static int keyboard_mode,held[6],click_x,click_y,click_pending;
enum { PANIC=1, ACTION=2, PAUSE_GAME=8, ITEM=256, STOP=512, RUN_LEFT=1024, RUN_RIGHT=2048 };
static int burst,burst_time,last_x,last_y,on_object,run_wait,run_dir,run_target;
static int item_hold,item_delay,items,panic_presses,release_gap,in_game;
static void tap(int mask){pulse=mask;pulse_frames=3;}
static int pause_requested;
static int paused(void){return room_cursor() && pause_requested;}
static int camera_x(void){return g_ram[0x13]+256*g_ram[0x14];}
static int run_distance(void){
    // Through the left corridor the camera wraps from 0 to 65535.
    // The target stays within a screen of the actor in this 16-bit space.
    return (int16_t)(run_target-camera_x()-g_ram[0x202]-8);
}
static void cancel_gestures(void){
    burst=burst_time=run_wait=run_dir=item_hold=item_delay=items=panic_presses=click_pending=0;
    held[SDL_BUTTON_LEFT]=0;
    pulse_frames=0;
}
static void field_click(int x,int y){
    int near=abs(x-last_x)<=10 && abs(y-last_y)<=10;
    if(!burst_time || !near)burst=0;
    last_x=x;last_y=y;
    burst_time=18;
    burst++;
    run_wait=0;
    if(burst<3)run_dir=0;
    if(burst>=3){
        items=item_hold=item_delay=0;
        click_pending=held[SDL_BUTTON_LEFT]=0;
        if(pulse!=PANIC)pulse_frames=0;
        if(panic_presses<6)panic_presses++;
    }else if(burst==2){
        // Allow a third click to supersede the run. Never run through a hotspot.
        if(!on_object && !items && !item_hold && g_ram[0x180]==0xa0){
            run_target=camera_x()+x;
            run_wait=9;
        }
    }else{
        on_object=g_ram[0x180]!=0xa0 && abs(g_ram[0xf30]+10-x)<=10 &&
                  abs(g_ram[0xf32]+10-y)<=10;
        click_x=mx;click_y=my;
        click_pending=item_hold || items ? 12 : 2;
        held[SDL_BUTTON_LEFT]=ACTION;
    }
}
static void advance_gestures(void){
    if(burst_time && !--burst_time)burst=0;
    if(!room_cursor())run_dir=run_wait=0;
    if(burst==1 && g_ram[0x180]!=0xa0)on_object=1;
    if(run_wait && !--run_wait && !on_object && g_ram[0x180]==0xa0){
        int dx=run_distance();
        if(abs(dx)>28){
            run_dir=dx>0?1:-1;
            tap(dx>0?RUN_RIGHT:RUN_LEFT);
        }
    }else if(run_dir && !pulse_frames && !panic_presses){
        // Sprite 33 is screen-relative. Account for scrolling and braking.
        int dx=run_distance();
        if(dx*run_dir<=14){
            run_dir=0;
            tap(STOP);
        }
    }
    if(!pulse_frames && !release_gap && panic_presses){
        --panic_presses;tap(PANIC);
    }
    release_gap=pulse_frames>0;
}
// Both hover and click use the same bounds in the unfiltered SNES image.
static int menu_hit(void){
    int x,y;
    if(!screen_point(mx,my,full_frame,&x,&y))return -1;
    if(x<28 || x>=124 || y<44 || y>=164)return -1;
    int row=(y-44)/24;
    if(row==2){
        // Continue is dimmed without a save. Compare against other lettering
        // in this same frame so the title fade does not affect the threshold.
        int level[3]={0};
        for(int j=0;j<3;j++)
            for(int v=49+j*24;v<63+j*24;v++)
                for(int u=32;u<96;u++){
                    int green=(pixels[v*256+u]>>8)&255;
                    if(green>level[j])level[j]=green;
                }
        if(level[2]*4<3*SDL_max(level[0],level[1]))return -1;
    }
    return row;
}
static void target_menu(int row,int confirm){
    if(row!=menu_goal)steps=0;
    menu_goal=row;
    confirm_menu=confirm && row>=0;
}
static void release_mouse(void){
    memset(held,0,sizeof held);
    cancel_gestures();
    edge_dx=edge_dy=0;
    moved=release_gap=0;
    target_menu(-1,0);
    delay=0;
}
static void mouse_event(SDL_Event e){
    if(e.type==SDL_WINDOWEVENT && e.window.event==SDL_WINDOWEVENT_FOCUS_LOST){
        release_mouse();
    }
    if(e.type==SDL_WINDOWEVENT && e.window.event==SDL_WINDOWEVENT_LEAVE && !confirm_menu)
        target_menu(-1,0);
    if(e.type==SDL_MOUSEMOTION){
        mx=e.motion.x;my=e.motion.y;moved=1;
    }
    if(e.type==SDL_MOUSEWHEEL){
        int dy=SDL_clamp(e.wheel.y,-12,12);
        if(e.wheel.direction==SDL_MOUSEWHEEL_FLIPPED)dy=-dy;
        if(!dy || paused())return;
        if(room_cursor()){
            items=SDL_clamp(items-dy,-12,12);
        }else if(menu_row()>=0){
            target_menu(-1,0);
            tap(dy>0?16:32);
        }
    }
    if(e.type!=SDL_MOUSEBUTTONDOWN && e.type!=SDL_MOUSEBUTTONUP)return;
    mx=e.button.x;my=e.button.y;moved=1;
    int b=e.button.button;
    if(b<1 || b>5)return;
    if(e.type==SDL_MOUSEBUTTONUP){held[b]=0;return;}
    if(b==SDL_BUTTON_MIDDLE && room_cursor()){
        // Pausing suspends the current run. Keep its world-space brake point.
        int direction=run_dir;
        release_mouse();
        run_dir=direction;
        tap(PAUSE_GAME);
        return;
    }
    if(paused())return;
    if(b==SDL_BUTTON_RIGHT && in_game){
        release_mouse();tap(STOP);return;
    }
    int x,y;
    if(!screen_point(mx,my,source,&x,&y))return;
    if(b==SDL_BUTTON_LEFT && menu_row()>=0){
        target_menu(menu_hit(),1);return;
    }
    if(b==SDL_BUTTON_LEFT && room_cursor()){
        if(y>=160){items=SDL_min(12,items+1);}
        else field_click(x,y);
        return;
    }
    int key=b==SDL_BUTTON_LEFT?(in_game?PANIC:PAUSE_GAME):
            b==SDL_BUTTON_RIGHT?PANIC:b==SDL_BUTTON_X1?ITEM:b==SDL_BUTTON_X2?STOP:0;
    if(key){held[b]=key;tap(key);}
}
static uint16_t cursor_position(uint16_t xy){
    if(keyboard_mode || !room_cursor() || g_ppu->oam[1]!=0x31a0)return xy;
    int x=xy&255,y=xy>>8;
    if(x==10 && !g_ram[0xf30])x+=edge_dx;
    if(y==10 && !g_ram[0xf32])y+=edge_dy;
    return (uint16_t)(x|(y<<8));
}
static int mouse_controls(void){
    // Let the game resolve the hotspot at the press position for one
    // frame before sending Y, even for a down/up pair in one SDL poll.
    int row=menu_row();
    if(row>=0 && (!menu_visible || moved) && !confirm_menu)
        target_menu(menu_hit(),0);
    menu_visible=row>=0;
    if(row>=0 || g_ram[0x181]==0x34)in_game=pause_requested=0;
    if(room_cursor())in_game=1;
    if(!paused())advance_gestures();
    int aim=click_pending;
    int px=aim?click_x:mx,py=aim?click_y:my;
    int x,y;
    int point=!paused() && room_cursor() && screen_point(px,py,source,&x,&y) && y<160;
    if(!room_cursor())edge_dx=edge_dy=0;
    if(point && (moved || aim)){
        // The guest stores a nonnegative coordinate 10 pixels before
        // the tip. Retain the clipped part only for drawing the arrow.
        edge_dx=SDL_min(0,x-10);
        edge_dy=SDL_min(0,y-10);
        g_ram[0xf30]=(uint8_t)SDL_clamp(x-10,0,223);
        g_ram[0xf32]=(uint8_t)SDL_clamp(y-10,0,143);
    }
    // Hold A while stepping through occupied slots. Release A to equip,
    // then allow the game to restore the pointer before dispatching Y.
    if(items && !item_hold && !pulse_frames && !panic_presses && !run_dir && !run_wait){
        item_hold=24;
        item_delay=12;
    }
    if(item_hold){
        if(item_delay) --item_delay;
        else if(items){
            int dir=items>0?1:-1;
            items-=dir;
            tap(dir>0?128:64);
            item_delay=11;
            item_hold=14;
        }
        --item_hold;
        int direction=pulse_frames ? pulse : 0;
        if(pulse_frames)--pulse_frames;
        return ITEM|direction;
    }
    if(aim && !items){
        --click_pending;
        moved=(mx!=px || my!=py);
        if(aim>1)return 0;
        tap(2);
    }else if(!aim)moved=0;
    if(delay>0)delay--;
    if(menu_goal>=0 && !delay){
        if(row<0 || steps++>5)target_menu(-1,0);
        else if(row==menu_goal){
            // STEREO / MONAURAL accepts a direction, not Start.
            if(confirm_menu)tap(row==4?128:PAUSE_GAME);
            target_menu(-1,0);
        }else{
            // Leave a released frame between directional pulses.
            tap(row<menu_goal?32:16);
            pulse_frames=2;
            delay=4;
        }
    }
    int word=0;
    if(pulse_frames>0){pulse_frames--;word|=pulse;}
    for(int i=1;i<=5;i++)word|=held[i];
    return word;
}
#endif

// Independent, geometric arrow for host screens.
static uint32_t menu_arrow[16][16];
static void make_arrow(void){
    for(int y=0;y<14;y++)for(int x=0;x<14;x++){
        if(x>2*y || y>2*x || x+y>17)continue;
        menu_arrow[y][x]=x+y>=16?0x999999:0xffffff;
    }
}

// Keep the guest framebuffer pristine for menu recognition and comparisons.
// The cursor enters the same RGB and scanline passes as the rest of the menu.
static const uint32_t *presentation_pixels(int replay){
    static uint32_t menu[256*224];
    int row=menu_row();
    if(row<0)return pixels;
    int x=16,y=50+row*24;
#ifndef __SWITCH__
    if(!keyboard_mode){
        if((!replay && SDL_GetMouseFocus()!=window) ||
           !screen_point(mx,my,full_frame,&x,&y))return pixels;
    }
#endif
    memcpy(menu,pixels,sizeof menu);
    for(int j=0;j<16 && y+j<224;j++)
        for(int i=0;i<16 && x+i<256;i++)
            if(menu_arrow[j][i])menu[(y+j)*256+x+i]=menu_arrow[j][i];
    return menu;
}
