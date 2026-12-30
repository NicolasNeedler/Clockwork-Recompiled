#pragma once
#include <math.h>

// All measurements are in SDL logical pixels. The picture is composited last.
enum { SIDE=200, BORDER=30 };
static const SDL_Rect glass={SIDE,BORDER,1280-2*SIDE,720-2*BORDER};
enum DisplayMode { CLEAN, CRT_FLAT, CRT_MONITOR, MODE_COUNT };
static enum DisplayMode display_mode=CLEAN;
static int clamp8(int n){return n<0?0:n>255?255:n;}
static uint32_t rgb(int r,int g,int b){
    return (clamp8(r)<<16)|(clamp8(g)<<8)|clamp8(b);
}
static int grain(int x,int y){
    uint32_t v=(x+1280u*y)*0x9e3779b9u;
    v=(v^(v>>16))*0x85ebca6bu;
    return (int)(v>>29)-3;
}
enum { CRT_W=512,CRT_H=672 };
// Tube coordinates run from -1 to 1. Both modes use the same bounding box.
static const float bow_x=.023f,bow_y=.029f;
static SDL_FPoint project(float u,float v){
    return (SDL_FPoint){640.f+glass.w*.5f*u*(1.f-bow_x*v*v),
                        360.f+glass.h*.5f*v*(1.f-bow_y*u*u)};
}
static void unproject(float x,float y,float *u,float *v){
    float a=(x-640.f)*2/glass.w,b=(y-360.f)*2/glass.h;
    *u=a;*v=b;
    for(int i=0;i<4;i++){
        *u=a/(1.f-bow_x*(*v)*(*v));
        *v=b/(1.f-bow_y*(*u)*(*u));
    }
}
static int screen_point(int x,int y,SDL_Rect src,int *gx,int *gy){
    if(x<glass.x || y<glass.y || x>=glass.x+glass.w || y>=glass.y+glass.h)return 0;
    float u,v;
    if(display_mode==CRT_MONITOR){
        unproject(x+.5f,y+.5f,&u,&v);
        if(fabsf(u)>1.f || fabsf(v)>1.f)return 0;
    }else{
        u=(x+.5f-640.f)*2/glass.w;v=(y+.5f-360.f)*2/glass.h;
    }
    *gx=src.x+SDL_clamp((int)((1+u)*.5f*src.w),0,src.w-1);
    *gy=src.y+SDL_clamp((int)((1+v)*.5f*src.h),0,src.h-1);
    return 1;
}
static float bell(float v){return 1.f/(1.f+v*v);}
static uint32_t cabinet(int x,int y){
    float dx=fabsf(x+.5f-640),dy=fabsf(y+.5f-360);
    float edge=fminf(496-dx,356-dy);
    float noise=grain(x,y)*.43f;
    if(edge<0){
        // Woven graphite surround with a soft shadow from the case.
        int a=(x+y)&15,b=(x-y+720)&15;
        int thread=((a<8)==(b<8)?a:b)&7;
        float l=7+22*bell((thread-3)*.65f);
        l*=1-.83f*bell(edge/10);
        return 0xff000000u|rgb(l,l,l+1);
    }
    float outer=fminf(476-dx,344-dy);
    if(outer<0){
        float l=27+noise+6*(1-y/720.f)+6*bell((x-330)/190.f);
        if(edge<1)l=9;
        else if(edge<2)l=y<360?59:38;
        else if(edge<4)l+=5;
        if(outer>-1.2f)l+=y>360?17:5;
        return 0xff000000u|rgb(l,l,l+2);
    }
    if(dx<420 && dy<310)return 0;
    float u,v;
    unproject(x+.5f,y+.5f,&u,&v);
    float ex=(fabsf(u)-1)*glass.w*.5f,ey=(fabsf(v)-1)*glass.h*.5f;
    float dist=fmaxf(ex,ey);
    if(dist<-.9f)return 0;
    float fx=(476-dx)/(476-.5f*glass.w*(1-bow_x*v*v));
    float fy=(344-dy)/(344-.5f*glass.h*(1-bow_y*u*u));
    float t=fminf(fx,fy);
    float ridge=bell((fx-fy)*18);
    float side=fx<fy;
    float shine=side?bell((y-292)/165.f):bell((x-438)/180.f)+.7f*bell((x-900)/120.f);
    float l=11+noise+(side?21:13)*shine+7*t-15*ridge;
    l-=9*bell(outer/2.f);
    if(dist<3.4f)l=4+3*shine;
    else if(dist<5)l=16+9*shine;
    float blue=dist<4?0:shine*6;
    unsigned alpha=clamp8((int)((dist+.9f)*180));
    return (alpha<<24)|rgb(l,l,l+blue);
}
static SDL_Texture *make_panels(SDL_Renderer *r){
    SDL_Surface *s=SDL_CreateRGBSurfaceWithFormat(0,1280,720,32,SDL_PIXELFORMAT_ARGB8888);
    if(!s)Die(SDL_GetError());
    for(int y=0;y<720;y++){
        uint32_t *p=(uint32_t*)((uint8_t*)s->pixels+y*s->pitch);
        for(int x=0;x<1280;x++)p[x]=cabinet(x,y);
    }
    SDL_Texture *t=SDL_CreateTextureFromSurface(r,s);
    SDL_FreeSurface(s);
    if(!t || SDL_SetTextureBlendMode(t,SDL_BLENDMODE_BLEND) ||
       SDL_SetTextureScaleMode(t,SDL_ScaleModeLinear))Die(SDL_GetError());
    return t;
}
// The z-buffer is unnecessary for a convex sheet without self-occlusion.
static void draw_glass(SDL_Renderer *r,SDL_Texture *tex,SDL_Rect out){
    enum { W=40,H=30 };
    static SDL_Vertex vertices[(W+1)*(H+1)];
    static int indices[6*W*H];
    static int last_w,last_h;
    if(last_w!=out.w || last_h!=out.h){
        last_w=out.w;last_h=out.h;
        int k=0;
        for(int j=0;j<=H;j++)for(int i=0;i<=W;i++){
            int n=j*(W+1)+i;
            float x=(float)i/W,y=(float)j/H;
            SDL_FPoint p=project(2*x-1,2*y-1);
            // Extend the terminal half pixel under the antialiased rim.
            if(i==0 || i==W)p.x+=i?1:-1;
            if(j==0 || j==H)p.y+=j?1:-1;
            vertices[n]=(SDL_Vertex){p,{255,255,255,255},{x*out.w/CRT_W,y*out.h/CRT_H}};
            if(i<W && j<H){
                indices[k++]=n;indices[k++]=n+1;indices[k++]=n+W+1;
                indices[k++]=n+1;indices[k++]=n+W+2;indices[k++]=n+W+1;
            }
        }
    }
    if(SDL_RenderGeometry(r,tex,vertices,(W+1)*(H+1),indices,6*W*H))Die(SDL_GetError());
}
// Diffuse spill on the inner bevel, sampled from the current picture.
static void reflections(SDL_Renderer *r,const uint32_t *frame,SDL_Rect src){
    enum { N=32 };
    SDL_Vertex v[3*(N+1)];
    int idx[12*N];
    int k=0;
    for(int i=0;i<N;i++)for(int j=0;j<2;j++){
        int n=i*3+j;
        idx[k++]=n;idx[k++]=n+1;idx[k++]=n+3;
        idx[k++]=n+1;idx[k++]=n+4;idx[k++]=n+3;
    }
    for(int side=0;side<4;side++){
        int vertical=side<2,sign=(side&1)?1:-1;
        for(int i=0;i<=N;i++){
            float q=2.f*i/N-1.f;
            SDL_FPoint p=project(vertical?sign:q,vertical?q:sign);
            SDL_FPoint end={640+(vertical?sign:q)*475,360+(vertical?q:sign)*343};
            int sum[3]={0};
            for(int a=-12;a<=12;a+=3)for(int b=4;b<=22;b+=3){
                int len=vertical?src.h:src.w;
                int along=SDL_clamp(i*len/N+a,0,len-1);
                int x=vertical?(sign<0?b:src.w-1-b):along;
                int y=vertical?along:(sign<0?b:src.h-1-b);
                uint32_t c=frame[(src.y+y)*256+src.x+x];
                for(int h=0;h<3;h++)sum[h]+=(c>>(16-8*h))&255;
            }
            SDL_Color color={sum[0]/63,sum[1]/63,sum[2]/63,0};
            for(int j=0;j<3;j++){
                float f=j==0?.14f:j==1?.3f:1;
                color.a=j==1?90:0;
                SDL_FPoint pos={p.x+(end.x-p.x)*f,p.y+(end.y-p.y)*f};
                v[i*3+j]=(SDL_Vertex){pos,color,{0,0}};
            }
        }
        SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_ADD);
        if(SDL_RenderGeometry(r,NULL,v,3*(N+1),idx,k))Die(SDL_GetError());
    }
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_NONE);
}


// Beam profile per intensity. The bright core widens as the phosphor saturates.
// Table lookup keeps the per-frame path integer-only on the Switch CPU.
static uint8_t beam[2][256];
static void init_beam(void){
    for(int i=0;i<256;i++){
        float f=i/255.f;
        beam[0][i]=clamp8((int)(i*(1.59f-.46f*f)+.5f));
        beam[1][i]=clamp8((int)(i*(.51f+.19f*f)+.5f));
    }
}

static SDL_Texture *make_beam_texture(SDL_Renderer *r){
    init_beam();
    SDL_Texture *t=SDL_CreateTexture(r,SDL_PIXELFORMAT_RGB888,SDL_TEXTUREACCESS_STREAMING,CRT_W,CRT_H);
    if(!t || SDL_SetTextureScaleMode(t,SDL_ScaleModeLinear))Die(SDL_GetError());
    return t;
}
static inline uint32_t beam_pixel(uint32_t c,uint32_t near,uint32_t far,
                                  uint32_t up,uint32_t down,int *gap){
    int core=0,tail=0;
    for(int k=0;k<24;k+=8){
        int a=(c>>k)&255,b=(near>>k)&255,d=(far>>k)&255;
        int halo=((up>>k)&255)+((down>>k)&255);
        // Slight horizontal bandwidth loss plus vertical spill from neighbours.
        int v=(43*a+16*b+3*d+2*halo+32)>>6;
        if(v>255)v=255;
        core|=beam[0][v]<<k;
        tail|=beam[1][v]<<k;
    }
    *gap=tail;
    return core;
}
static void draw_beam(SDL_Renderer *r,SDL_Texture *t,const uint32_t *frame,SDL_Rect src){
    SDL_Rect out={0,0,2*src.w,3*src.h};
    int pitch;
    void *base;
    SDL_Rect upload={0,0,SDL_min(out.w+1,CRT_W),SDL_min(out.h+1,CRT_H)};
    if(SDL_LockTexture(t,&upload,&base,&pitch))Die(SDL_GetError());
    for(int y=0;y<src.h;y++){
        const uint32_t *p=frame+256*(y+src.y)+src.x;
        const uint32_t *u=y?p-256:p,*d=y+1<src.h?p+256:p;
        uint32_t *a=(uint32_t*)((uint8_t*)base+y*3*pitch);
        uint32_t *b=a+pitch/4,*gap=b+pitch/4;
        for(int x=0;x<src.w;x++){
            uint32_t left=x?p[x-1]:p[x],right=x+1<src.w?p[x+1]:p[x];
            int dim;
            a[x*2]=b[x*2]=beam_pixel(p[x],left,right,u[x],d[x],&dim);
            gap[x*2]=dim;
            a[x*2+1]=b[x*2+1]=beam_pixel(p[x],right,left,u[x],d[x],&dim);
            gap[x*2+1]=dim;
        }
        // Duplicate the last column/row for linear taps outside a cropped room.
        if(out.w<upload.w){
            a[out.w]=a[out.w-1];b[out.w]=b[out.w-1];gap[out.w]=gap[out.w-1];
        }
        if(y+1==src.h && out.h<upload.h)
            memcpy(gap+pitch/4,gap,upload.w*sizeof(*gap));
    }
    SDL_UnlockTexture(t);
    if(display_mode==CRT_MONITOR)draw_glass(r,t,out);
    else if(SDL_RenderCopy(r,t,&out,&glass))Die(SDL_GetError());
}
// Match RGB stripes to display pixels so they do not beat against window scaling.
static void draw_mask(SDL_Renderer *r,SDL_Texture **cache){
    float sx,sy;
    SDL_RenderGetScale(r,&sx,&sy);
    int w=SDL_clamp((int)(glass.w*sx+.5f),1,3840);
    int h=SDL_clamp((int)(glass.h*sy+.5f),1,2160);
    int old_w=0,old_h=0;
    if(*cache)SDL_QueryTexture(*cache,NULL,NULL,&old_w,&old_h);
    if(w!=old_w || h!=old_h){
        if(*cache)SDL_DestroyTexture(*cache);
        SDL_Surface *s=SDL_CreateRGBSurfaceWithFormat(0,w,h,32,SDL_PIXELFORMAT_RGB888);
        if(!s)Die(SDL_GetError());
        for(int y=0;y<h;y++){
            uint32_t *row=(uint32_t*)((uint8_t*)s->pixels+y*s->pitch);
            float v=2.f*(y+.5f)/h-1;
            for(int x=0;x<w;x++){
                float u=2.f*(x+.5f)/w-1;
                float light=1-.075f*(u*u*u*u+v*v*v*v);
                int bright=(int)(255*light),low=(int)(193*light);
                row[x]=rgb(x%3==0?bright:low,x%3==1?bright:low,x%3==2?bright:low);
            }
        }
        *cache=SDL_CreateTextureFromSurface(r,s);
        SDL_FreeSurface(s);
        if(!*cache || SDL_SetTextureBlendMode(*cache,SDL_BLENDMODE_MOD))Die(SDL_GetError());
    }
    if(SDL_RenderCopy(r,*cache,NULL,&glass))Die(SDL_GetError());
}
