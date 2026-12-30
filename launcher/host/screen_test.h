#ifndef __SWITCH__
#include "beam_frame_driver.h"
// Deterministic RU Quick Start routes. Only the pointer uses WRAM, just
// like the live mouse. All transitions are triggered by controller inputs.
extern unsigned ct_scroll_pairs, ct_scroll_errors;
static int route, bathroom_samples, bad_scroll;
static int route_input(int i,int word){
    if(i>1580 && i<=1590)return 32;
    if((i>=2060 && i<=2062)||(i>=2690 && i<=2692))return RUN_LEFT;
    if(route==1 && i>=3280 && i<=3282)return RUN_LEFT;
    if(route==4 && ((i>=3280 && i<=3282)||(i>=4100 && i<=4102)))return RUN_LEFT;
    int x=route==1?68:route==2?156:145;
    int y=route==3?82:80;
    int move=route==1?4060:3250;
    int click=route==1?4070:3270;
    if(route==4)return word;
    if(route==3 && i>=4180){move=4180;click=4200;x=130;y=80;}
    if(i==move || (i>=click && i<click+3)){
        g_ram[0xf30]=x;
        g_ram[0xf32]=y;
    }
    return i>=click && i<click+3?ACTION:word;
}
static void check_layers(const Ppu *p,unsigned line,void *ctx){
    int i=*(int*)ctx;
    if(line!=40 && line!=140)return;
    if(line==40 && i%120==0){
        printf("frame %d BG1 %u,%u BG2 %u,%u BG3 %u,%u mask %02x\n",i,
            p->hScroll[0],p->vScroll[0],p->hScroll[1],p->vScroll[1],
            p->hScroll[2],p->vScroll[2],p->screenEnabled[0]);
    }
    if(route==1 && i>=4500 && i<=5450){
        bathroom_samples++;
        if(p->screenEnabled[0]!=4 || p->vScroll[0]!=1016 || p->vScroll[1]!=1016)
            bad_scroll++;
    }
}
#endif
