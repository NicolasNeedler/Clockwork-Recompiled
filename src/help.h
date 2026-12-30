// Startup diagrams share LANGUAGE's palette, ROM lettering and 256x224 surface.
static const uint32_t paper=0xeeeef1,gold=0xe0b860,edge=0x74747a;
static void stroke(int x,int y,int u,int v,uint32_t color){
    int dx=abs(u-x),dy=-abs(v-y),sx=x<u?1:-1,sy=y<v?1:-1,e=dx+dy;
    for(;;){
        if((unsigned)x<256 && (unsigned)y<224)pixels[y*256+x]=color;
        if(x==u && y==v)break;
        int d=e*2;
        if(d>=dy){e+=dy;x+=sx;}
        if(d<=dx){e+=dx;y+=sy;}
    }
}
static void outline(int x,int y,int w,int h,int radius,uint32_t c){
    int r=radius,a=x+w-1,b=y+h-1;
    stroke(x+r,y,a-r,y,c);stroke(x+r,b,a-r,b,c);
    stroke(x,y+r,x,b-r,c);stroke(a,y+r,a,b-r,c);
    stroke(x,y+r,x+r,y,c);stroke(a-r,y,a,y+r,c);
    stroke(x,b-r,x+r,b,c);stroke(a-r,b,a,b-r,c);
}
static void label(int x,int y,const char *s,int active){
    lettering(pixels,s,x,y,active);
}
// Resample ROM cells to 6x10 with area coverage for small callouts.
static void small(int x,int y,const char *s,uint32_t color){
    for(;*s;s++,x+=6){
        const unsigned char *g=menu_glyph(*s);
        if(!g)continue;
        for(int j=0;j<10;j++)for(int i=0;i<5;i++){
            int sum=0;
            for(int v=0;v<7;v++){
                int row=2+(j*7+v)/5;
                for(int u=0;u<7;u++){
                    int bit=7-(i*7+u)/5;
                    if(((g[row*2]|g[row*2+1])>>bit)&1)sum++;
                }
            }
            if(sum>=10){
                unsigned a=SDL_min(255,sum*7);
                pixels[(y+j)*256+x+i]=((((color&0xff00ff)*a)>>8)&0xff00ff)|
                    ((((color&0xff00)*a)>>8)&0xff00);
            }
        }
    }
}
static void cap(int x,int y,int w,const char *s){
    outline(x,y,w,14,1,*s?gold:edge);
    if(*s)small(x+(w-6*(int)strlen(s)+1)/2,y+2,s,gold);
}
static void wire(int x,int y,int u,int v,int a,int b){
    stroke(x,y,u,v,edge);stroke(u,v,a,b,edge);
}
static void function_key(int cx,int y,const char *digits,const char *action){
    int x=cx-3*(1+(int)strlen(digits));
    small(x,y,"F",gold);
    small(x+6,y,digits,gold);
    small(cx-3*(int)strlen(action),y+14,action,paper);
}
static void input_hint(void){
    small(57,182,"F2",gold);
    small(76,182,"SWITCH INPUT IN GAME",paper);
}
static void desk_page(void){
    label(96,5,"KEYBOARD",0);
    outline(47,54,164,68,3,paper);
    for(int row=0;row<3;row++){
        int y=58+row*15,x=51+row*4;
        cap(x,y,14,row==0?"Q":row==1?"A":"Z");
        cap(x+16,y,14,row==0?"W":row==1?"S":"X");
        for(int k=0;k<(row==0?4:3);k++)cap(x+(row?32:37)+15*k,y,13,"");
    }
    cap(134,73,34,"ENTER");cap(133,88,36,"SHIFT");
    outline(62,104,22,13,1,edge);outline(91,104,78,13,1,edge);
    for(int i=0;i<4;i++){
        int x=173+(i==3?11:i*11),y=i==3?94:106;
        outline(x,y,10,11,1,gold);
        int dx=i==0?-1:i==2?1:0,dy=i==3?-1:i==1?1:0;
        x+=4;y+=5;
        stroke(x-2*dx,y-2*dy,x+2*dx,y+2*dy,gold);
        for(int a=-2;a<=2;a+=4)stroke(x+2*dx,y+2*dy,x+a*dy,y+a*dx,gold);
    }
    small(54,29,"RUN",paper);
    wire(57,56,57,43,73,43);stroke(73,43,73,56,edge);
    small(4,75,"INSPECT",paper);stroke(46,80,54,80,edge);
    small(8,100,"PANIC",paper);wire(39,104,44,104,57,95);
    small(87,30,"STOP",paper);wire(85,79,85,49,92,42);stroke(84,79,85,79,edge);
    small(128,28,"PAUSE",paper);wire(159,72,159,47,150,41);
    small(178,28,"SELECT",paper);wire(170,95,178,87,178,46);stroke(178,46,184,40,edge);
    small(215,101,"CURSOR",paper);stroke(205,106,212,106,edge);
    small(76,129,"ITEM",paper);wire(83,102,89,108,89,126);
    small(52,146,"HOLD X THEN LEFT OR RIGHT",paper);
    function_key(20,168,"2","INPUT");
    function_key(58,168,"3","VIDEO");
    function_key(95,168,"5","SAVE");
    function_key(130,168,"6","LOAD");
    function_key(187,168,"11","FULLSCREEN");
    small(226,168,"ESC",gold);small(223,182,"MENU",paper);
}
static void mouse_page(void){
    label(108,5,"MOUSE",0);
    // Outline of the mouse and two separate switches.
    int rim[][2]={{0,46},{10,47},{19,50},{25,56},{29,66},{30,81},
        {28,101},{30,122},{29,136},{26,145},{20,152},{12,156},{0,158}};
    for(int d=-1;d<=1;d+=2){
        for(int i=1;i<13;i++)
            stroke(128+d*rim[i-1][0],rim[i-1][1],128+d*rim[i][0],rim[i][1],paper);
        wire(128+d*29,89,128+d*17,93,128+d*7,93);
        stroke(128+d*7,93,128+d*4,90,edge);
        stroke(128+d*4,90,128,90,edge);
        small(d<0?109:142,68,d<0?"L":"R",gold);
    }
    wire(128,45,128,34,136,26);
    stroke(128,47,128,58,paper);stroke(128,83,128,90,paper);
    outline(123,59,11,24,4,gold);
    for(int y=64;y<=78;y+=3)stroke(126,y,130,y,gold);
    small(10,32,"LEFT CLICK",gold);small(10,46,"WALK",paper);small(10,57,"INSPECT",paper);
    wire(73,37,82,37,106,65);
    small(10,72,"DOUBLE CLICK",gold);small(10,85,"RUN",paper);
    stroke(84,76,106,76,edge);
    small(10,106,"RAPID CLICKS",gold);small(10,119,"PANIC",paper);
    wire(84,110,93,110,108,83);
    small(178,38,"RIGHT CLICK",gold);small(178,51,"STOP",paper);
    wire(148,63,169,42,174,42);
    small(178,80,"SCROLL",gold);small(178,93,"PICK ITEM",paper);
    wire(134,80,155,85,175,85);
    small(178,120,"PRESS WHEEL",gold);small(178,133,"PAUSE",paper);
    wire(132,82,165,115,175,124);
    small(28,148,"MOVE CURSOR",paper);
    wire(97,152,110,139,110,127);
    input_hint();
}
static void pad_page(void){
    label(100,4,"GAMEPAD",0);
    int hull[][2]={{128,72},{110,72},{103,66},{82,66},{72,76},{61,103},
        {59,154},{62,165},{70,169},{78,166},{94,142},{128,142}};
    for(int s=-1;s<=1;s+=2){
        for(int i=1;i<12;i++)
            stroke(128+s*(128-hull[i-1][0]),hull[i-1][1],
                   128+s*(128-hull[i][0]),hull[i][1],paper);
        int x=128+s*36;
        cap(x-12,50,25,s<0?"LB":"RB");
        stroke(x+s*13,57,x+s*24,57,edge);
        int a=s<0?88:142,b=s<0?90:125;
        outline(a-10,b-10,21,21,6,edge);outline(a-6,b-6,13,13,4,edge);
    }
    small(17,52,"RUN LEFT",paper);small(191,52,"RUN RIGHT",paper);
    outline(111,86,12,7,2,gold);outline(133,86,12,7,2,gold);
    wire(117,85,117,43,106,32);wire(139,85,139,43,150,32);
    small(33,26,"BACK",gold);small(62,26,"SELECT",paper);
    small(157,26,"START",gold);small(192,26,"MENU",paper);
    int cross[][2]={{93,94},{101,94},{101,102},{109,102},{109,110},{101,110},
        {101,118},{93,118},{93,110},{85,110},{85,102},{93,102},{93,94}};
    for(int i=1;i<13;i++)stroke(cross[i-1][0],cross[i-1][1]+14,cross[i][0],cross[i][1]+14,gold);
    stroke(47,120,83,120,edge);small(7,115,"CURSOR",paper);
    cap(163,73,14,"Y");cap(148,88,14,"X");cap(177,88,14,"B");cap(163,103,14,"A");
    stroke(178,79,205,79,edge);small(209,74,"STOP",paper);
    stroke(192,95,215,95,edge);small(219,90,"ITEM",paper);
    wire(178,110,191,110,204,123);small(209,119,"PANIC",paper);
    wire(155,102,159,136,200,154);small(204,150,"INSPECT",paper);
    small(53,182,"HOLD B THEN LEFT OR RIGHT",paper);
}
// SDL already maps mouse events into the renderer's 1280x720 logical area.
typedef struct {int x,y,visible;} MenuPointer;
static int menu_point(MenuPointer p,int *x,int *y){
    return p.visible && screen_point(p.x,p.y,full_frame,x,y);
}
static void draw_menu_pointer(MenuPointer p){
    int x,y;
    if(!menu_point(p,&x,&y))return;
    for(int j=0;j<16&&y+j<224;j++)for(int k=0;k<16&&x+k<256;k++)
        if(menu_arrow[j][k])pixels[(y+j)*256+x+k]=menu_arrow[j][k];
}
static int continue_hit(MenuPointer p){
    int x,y;
    return menu_point(p,&x,&y)&&x>=88&&x<168&&y>=198&&y<222;
}
static void follow_pointer(MenuPointer *p,SDL_Event e){
    if(e.type==SDL_MOUSEMOTION)*p=(MenuPointer){e.motion.x,e.motion.y,1};
    if(e.type==SDL_MOUSEBUTTONDOWN)*p=(MenuPointer){e.button.x,e.button.y,1};
}
static int help_held(void){
    const Uint8 *k=SDL_GetKeyboardState(NULL);
    return k[keys[3]] || k[keys[1]] || k[keys[8]] || k[SDL_SCANCODE_SPACE] ||
           (SDL_GetMouseState(NULL,NULL)&SDL_BUTTON_LMASK) || controller_word();
}
static int help_pages(SDL_Renderer *r,SDL_Texture *texture,SDL_Texture *panels,
                      SDL_Texture *beam,SDL_Texture **mask,MenuPointer pointer){
    int test=lang_test>=0;
    for(int page=0;page<3;page++){
        int armed=0,accepted=0,focus=0,highlight=continue_hit(pointer);
        printf("Controls %s\n",page==2?"GAMEPAD":page?"MOUSE":"KEYBOARD");fflush(stdout);
        for(int tick=0;;tick++){
            if(test){
                SDL_Event t={0};
                if(tick==1 || tick==2 || tick==3){
                    t.type=SDL_KEYDOWN;t.key.keysym.scancode=SDL_SCANCODE_F3;
                }else if(tick==0 || tick==4){
                    int kind=(lang_test+page)%3;
                    if(!kind){t.type=SDL_KEYDOWN;t.key.keysym.scancode=SDL_SCANCODE_RETURN;}
                    if(kind==1){t.type=SDL_MOUSEBUTTONDOWN;t.button.button=SDL_BUTTON_LEFT;t.button.clicks=1;t.button.x=640;t.button.y=640;}
                    if(kind==2){t.type=SDL_CONTROLLERBUTTONDOWN;t.cbutton.button=SDL_CONTROLLER_BUTTON_A;}
                }
                if(t.type)SDL_PushEvent(&t);
                if(tick>7)Die("Controls timeout");
            }
            SDL_Event e;
            while(SDL_PollEvent(&e)){
                if(e.type==SDL_QUIT)return 0;
                if(test && e.window.windowID)continue;
                if(e.type==SDL_CONTROLLERDEVICEADDED || e.type==SDL_CONTROLLERDEVICEREMOVED)connect_controller();
                if(e.type==SDL_MOUSEMOTION||e.type==SDL_MOUSEBUTTONDOWN){
                    follow_pointer(&pointer,e);focus=0;
                }else if(e.type==SDL_WINDOWEVENT&&e.window.event==SDL_WINDOWEVENT_LEAVE){
                    pointer.visible=0;
                }else if(e.type==SDL_CONTROLLERBUTTONDOWN||e.type==SDL_KEYDOWN){
                    pointer.visible=0;focus=1;
                }
                if(e.type==SDL_KEYDOWN && !e.key.repeat){
                    SDL_Scancode k=e.key.keysym.scancode;
                    if(k==SDL_SCANCODE_ESCAPE)continue;
                    if(k==SDL_SCANCODE_F3)toggle_display();
                    if(k==SDL_SCANCODE_F11)
                        SDL_SetWindowFullscreen(window,(SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN)?0:SDL_WINDOW_FULLSCREEN_DESKTOP);
                    if(armed && (k==keys[3] || k==keys[1] || k==keys[8] || k==SDL_SCANCODE_SPACE))accepted=1;
                }
                if(armed && e.type==SDL_MOUSEBUTTONDOWN && e.button.button==SDL_BUTTON_LEFT && e.button.clicks<=1 && continue_hit(pointer))accepted=1;
                if(armed && e.type==SDL_CONTROLLERBUTTONDOWN){
                    int b=e.cbutton.button;
                    if(b==SDL_CONTROLLER_BUTTON_START || b==SDL_CONTROLLER_BUTTON_A ||
                       b==SDL_CONTROLLER_BUTTON_X || b==SDL_CONTROLLER_BUTTON_B)accepted=1;
                }
            }
            if(accepted && (test || !help_held())){
                menu_sound(1);
                if(test && tick!=4)Die("Controls input leak");
                break;
            }
            memset(pixels,0,sizeof pixels);
            if(page==2)pad_page();else if(page)mouse_page();else desk_page();
            int active=focus||continue_hit(pointer);
            if(!accepted && active && !highlight)menu_sound(0);
            highlight=active;
            label(96,201,"CONTINUE",active);
            draw_menu_pointer(pointer);
            present_picture(r,texture,panels,beam,mask,pixels);
            if(test && tick<3){
                char path[96];
                snprintf(path,sizeof path,"build/help-%s-%d-%d.bmp",codes[lang_test],page,tick);
                SDL_Surface *s=SDL_CreateRGBSurfaceWithFormat(0,1280,720,32,SDL_PIXELFORMAT_RGB888);
                if(!s || SDL_RenderReadPixels(r,NULL,s->format->format,s->pixels,s->pitch) || SDL_SaveBMP(s,path))Die(SDL_GetError());
                SDL_FreeSurface(s);
            }
            SDL_RenderPresent(r);
            if(!accepted && (test || !help_held()))armed=1;
            SDL_Delay(16);
        }
    }
    release_mouse();
    return 1;
}

