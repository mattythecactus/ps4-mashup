/* Mashup PoC - FL-Studio-styled two-track mashup tool for PS4 (OpenOrbis + SDL2) */
#include <SDL2/SDL.h>
#include <orbis/Pad.h>
#include <orbis/UserService.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <ctype.h>
#include <dirent.h>
#include <sys/stat.h>
#include "dr_mp3.h"
#include "dr_wav.h"
#include "stb_truetype.h"
int stb_vorbis_decode_filename(const char *filename, int *channels, int *sample_rate, short **output);

#define W 1920
#define H 1080
#define OUTSR 48000
#define PI 3.14159265f
#define ASSETS "/app0/assets/"

/* ---------- FL Studio palette ---------- */
#define C_BG     0x0D0D0D
#define C_PANEL  0x1A1A1A
#define C_PANEL2 0x242424
#define C_LINE   0x333333
#define C_TEXT   0xE8E8E8
#define C_DIM    0x808080
#define C_MUTE   0x505050
#define C_ORANGE 0xFF8C00
#define C_ORANGE2 0xFFA500
#define C_GREEN  0x39D353
#define C_RED    0xFF4444
#define C_BLUE   0x4A9EFF
static const uint32_t ACC[2]={0xFF8C00,0x4A9EFF}; /* instrumental=orange, acapella=blue */

static uint32_t *fb,*bgb,*T;
static inline float clampf(float v,float a,float b){return v<a?a:v>b?b:v;}
static inline void px(int x,int y,uint32_t c,float a){
  if((unsigned)x>=W||(unsigned)y>=H||a<=0.004f) return; uint32_t*p=&T[y*W+x];
  if(a>=0.996f){*p=c;return;} uint32_t d=*p; int ia=(int)(a*256);
  int r=((d>>16)&255)+((((c>>16)&255)-(int)((d>>16)&255))*ia>>8);
  int g=((d>>8)&255)+((((c>>8)&255)-(int)((d>>8)&255))*ia>>8);
  int b=(d&255)+(((c&255)-(int)(d&255))*ia>>8); *p=(r<<16)|(g<<8)|b; }
static void rect(int x,int y,int w,int h,uint32_t c,float a){
  if(x<0){w+=x;x=0;} if(y<0){h+=y;y=0;} if(x+w>W)w=W-x; if(y+h>H)h=H-y; if(w<=0||h<=0)return;
  for(int j=y;j<y+h;j++){ if(a>=0.996f){uint32_t*p=&T[j*W+x]; for(int i=0;i<w;i++)p[i]=c;} else for(int i=x;i<x+w;i++)px(i,j,c,a);} }
static void rrect(float x,float y,float w,float h,float r,uint32_t c,float a,float t){
  float cx=x+w/2,cy=y+h/2,hw=w/2,hh=h/2;
  for(int j=(int)y-1;j<=(int)(y+h)+1;j++){ if(j<0||j>=H)continue;
    for(int i=(int)x-1;i<=(int)(x+w)+1;i++){
      float qx=fabsf(i+0.5f-cx)-(hw-r),qy=fabsf(j+0.5f-cy)-(hh-r); float ox=qx>0?qx:0,oy=qy>0?qy:0;
      float in=fmaxf(qx,qy); if(in>0)in=0; float d=sqrtf(ox*ox+oy*oy)+in-r;
      float cv= t>0? clampf(0.5f-(fabsf(d+t*0.5f)-t*0.5f),0,1) : clampf(0.5f-d,0,1);
      if(cv>0)px(i,j,c,cv*a);} } }
static void circle(float cx,float cy,float R,uint32_t c,float a,float t){
  for(int j=(int)(cy-R-2);j<=(int)(cy+R+2);j++) for(int i=(int)(cx-R-2);i<=(int)(cx+R+2);i++){
    float dx=i+0.5f-cx,dy=j+0.5f-cy; float d=sqrtf(dx*dx+dy*dy)-R;
    float cv= t>0? clampf(0.5f-(fabsf(d+t*0.5f)-t*0.5f),0,1) : clampf(0.5f-d,0,1); if(cv>0)px(i,j,c,cv*a);} }
static void line(float x0,float y0,float x1,float y1,float t,uint32_t c,float a){
  float mnx=fminf(x0,x1)-t-1,mxx=fmaxf(x0,x1)+t+1,mny=fminf(y0,y1)-t-1,mxy=fmaxf(y0,y1)+t+1;
  float vx=x1-x0,vy=y1-y0,ll=vx*vx+vy*vy; if(ll<1e-4f)ll=1e-4f;
  for(int j=(int)mny;j<=(int)mxy;j++) for(int i=(int)mnx;i<=(int)mxx;i++){
    float px_=i+0.5f-x0,py_=j+0.5f-y0; float h=clampf((px_*vx+py_*vy)/ll,0,1); float dx=px_-vx*h,dy=py_-vy*h;
    float cv=clampf(0.5f-(sqrtf(dx*dx+dy*dy)-t*0.5f),0,1); if(cv>0)px(i,j,c,cv*a);} }
static float mixf(uint32_t a,uint32_t b,float t){ t=clampf(t,0,1);
  int r=(int)(((a>>16)&255)*(1-t)+((b>>16)&255)*t),g=(int)(((a>>8)&255)*(1-t)+((b>>8)&255)*t),bb=(int)((a&255)*(1-t)+(b&255)*t); return (r<<16)|(g<<8)|bb; }

/* ---------- fonts ---------- */
typedef struct { unsigned char*bmp; int w,h,xo,yo; float adv; } Glyph;
typedef struct { Glyph g[96]; float tabw; } Font;
enum { F_CAP,F_LBL,F_BODY,F_TITLE,F_MID,F_BIG,NF };
static Font fonts[NF];
static unsigned char* readfile(const char*p,long*n){ FILE*f=fopen(p,"rb"); if(!f)return 0; fseek(f,0,SEEK_END); long s=ftell(f); fseek(f,0,SEEK_SET);
  unsigned char*b=malloc(s+1); if(fread(b,1,s,f)!=(size_t)s){} b[s]=0; fclose(f); if(n)*n=s; return b; }
static void font_bake(Font*F,stbtt_fontinfo*fi,float px_){
  float sc=stbtt_ScaleForPixelHeight(fi,px_*1.30f); F->tabw=0;
  for(int c=32;c<127;c++){ Glyph*g=&F->g[c-32]; int adv,lsb; stbtt_GetCodepointHMetrics(fi,c,&adv,&lsb); g->adv=adv*sc;
    g->bmp=stbtt_GetCodepointBitmap(fi,0,sc,c,&g->w,&g->h,&g->xo,&g->yo); if(c>='0'&&c<='9'&&g->adv>F->tabw)F->tabw=g->adv; } }
static void fonts_init(void){
  static stbtt_fontinfo m,s; unsigned char*mb=readfile(ASSETS"Inter-Medium.ttf",0),*sb=readfile(ASSETS"Inter-SemiBold.ttf",0);
  if(!mb||!sb) return; stbtt_InitFont(&m,mb,0); stbtt_InitFont(&s,sb,0);
  font_bake(&fonts[F_CAP],&s,11); font_bake(&fonts[F_LBL],&m,14); font_bake(&fonts[F_BODY],&m,17);
  font_bake(&fonts[F_TITLE],&s,23); font_bake(&fonts[F_MID],&s,30); font_bake(&fonts[F_BIG],&s,50); }
static float text_w(int f,const char*s,int tab,float sp){ float w=0; Font*F=&fonts[f];
  for(;*s;s++){ int c=(unsigned char)*s; if(c<32||c>126)c='?'; w+=((tab&&c>='0'&&c<='9')?F->tabw:F->g[c-32].adv)+sp; } return w; }
static float text(int f,float x,float y,const char*s,uint32_t col,float a,int tab,float sp){
  Font*F=&fonts[f];
  for(;*s;s++){ int c=(unsigned char)*s; if(c<32||c>126)c='?'; Glyph*g=&F->g[c-32]; float adv=g->adv,off=0;
    if(tab&&c>='0'&&c<='9'){ off=(F->tabw-adv)/2; adv=F->tabw; }
    if(g->bmp){ int gx=(int)(x+off+0.5f)+g->xo, gy=(int)y+g->yo;
      for(int j=0;j<g->h;j++) for(int i=0;i<g->w;i++){ unsigned char v=g->bmp[j*g->w+i]; if(v)px(gx+i,gy+j,col,a*v/255.0f);} }
    x+=adv+sp; } return x; }
static void text_c(int f,float xc,float y,const char*s,uint32_t c,float a,int tab,float sp){ text(f,xc-text_w(f,s,tab,sp)/2,y,s,c,a,tab,sp); }
static void text_r(int f,float xr,float y,const char*s,uint32_t c,float a,int tab,float sp){ text(f,xr-text_w(f,s,tab,sp),y,s,c,a,tab,sp); }

/* ---------- audio ---------- */
#define OUTSR 48000
typedef struct { int16_t*pcm; long n; int rate; char title[64]; float bpm; double pos; int playing; float vol; float bpm_mul; } Lane;
static Lane lane[2];
static SDL_AudioDeviceID adev;
static float master_vol=0.85f;
static int16_t*decode_wav(const char*path,long*n,int*sr){ /* minimal WAV (16-bit PCM) */
  FILE*f=fopen(path,"rb"); if(!f)return 0; char h[12]; if(fread(h,1,12,f)!=12){fclose(f);return 0;}
  if(memcmp(h,"RIFF",4)||memcmp(h+8,"WAVE",4)){fclose(f);return 0;}
  int16_t*pcm=0; long frames=0; int rate=0,chans=0;
  while(1){ char ch[8]; if(fread(ch,1,8,f)!=8)break; uint32_t sz; memcpy(&sz,ch+4,4);
    if(!memcmp(ch,"fmt ",4)){ uint16_t fmt,cb; fread(&fmt,2,1,f); fread(&cb,2,1,f); fread(&rate,4,1,f); fseek(f,4,SEEK_CUR); fread(&cb,2,1,f); fread(&fmt,2,1,f);
      if(fmt!=1){fclose(f);free(pcm);return 0;} chans=cb; }
    else if(!memcmp(ch,"data",4)){ long nf=sz/(chans*2); if(rate==0){fclose(f);free(pcm);return 0;}
      pcm=malloc(sz); if(fread(pcm,1,sz,f)!=sz){} frames=nf; }
    else fseek(f,sz,SEEK_CUR); if(sz&1)fseek(f,1,SEEK_CUR); }
  fclose(f); if(!pcm||frames==0)return 0; *n=frames; *sr=rate; /* downmix to stereo if mono */
  if(chans==1){ int16_t*p=malloc(frames*2*2); for(long i=0;i<frames;i++){ p[i*2]=pcm[i]; p[i*2+1]=pcm[i]; } free(pcm); pcm=p; }
  return pcm; }

static void audio_cb(void*u,Uint8*st,int len){ (void)u; int16_t*o=(int16_t*)st; int n=len/4;
  for(int i=0;i<n;i++){ float L=0,R=0;
    for(int d=0;d<2;d++){ Lane*ln=&lane[d]; if(!ln->pcm||!ln->playing)continue;
      float rate=ln->bpm_mul; double step=rate*ln->rate/(double)OUTSR;
      long p=(long)ln->pos; if(p>=0&&p<ln->n-1){ float f=(float)(ln->pos-p); int16_t*s=&ln->pcm[p*2];
        float l=(s[0]+(s[2]-s[0])*f)*(1/32768.0f); float r=(s[1]+(s[3]-s[1])*f)*(1/32768.0f);
        L+=l*ln->vol; R+=r*ln->vol; }
      ln->pos+=step; if(ln->pos>=ln->n-1){ln->pos=ln->n-1;ln->playing=0;} if(ln->pos<0)ln->pos=0; }
    float m=master_vol; L*=m; R*=m; L=clampf(L,-1,1); R=clampf(R,-1,1);
    o[i*2]=(int16_t)(L*32000); o[i*2+1]=(int16_t)(R*32000); } }

/* ---------- helpers ---------- */
static void fader(float x,float y,float w,float h,float v,uint32_t col){
  rrect(x,y,w,h,4,C_PANEL2,1,0); rrect(x,y+h*(1-v),w,h*v,4,col,1,0);
  rrect(x-2,y+h*(1-v)-6,w+4,12,3,C_TEXT,1,0); }
static void chan_strip(int d,float x,float y,float w,float h){
  Lane*ln=&lane[d]; uint32_t col=ACC[d];
  rrect(x,y,w,h,6,C_PANEL,1,0); rrect(x,y,w,24,6,col,1,0);
  text(F_LBL,x+8,y+5,d==0?"INSTRUMENTAL":"ACAPELLA",C_BG,1,0,0);
  /* mute/solo */
  rrect(x+8,y+32,40,22,4,ln->vol>0?C_GREEN:C_RED,1,0); text(F_CAP,x+14,y+37,ln->vol>0?"ON":"MUTE",C_BG,1,0,0);
  /* vol */
  text(F_CAP,x+8,y+62,"VOL",C_DIM,1,0,0); fader(x+8,y+78,20,h-120,ln->vol,col);
  /* bpm */
  char b[32]; snprintf(b,sizeof b,"%.0f",ln->bpm*ln->bpm_mul); text(F_MID,x+40,y+62,b,col,1,1,0);
  text(F_CAP,x+40,y+92,"BPM",C_DIM,1,0,0); }

/* ---------- main ---------- */
int main(int argc,char**argv){
  (void)argc;(void)argv;
  if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO)<0) return 1;
  SDL_Window*win=SDL_CreateWindow("Mashup PoC",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,W,H,0);
  SDL_Surface*surf=SDL_GetWindowSurface(win);
  fb=(uint32_t*)surf->pixels; T=malloc(W*H*4); bgb=malloc(W*H*4);
  memset(bgb,0,W*H*4); for(int i=0;i<W*H;i++)bgb[i]=C_BG;
  fonts_init();
  SDL_AudioSpec w={0},g; w.freq=OUTSR; w.format=AUDIO_S16SYS; w.channels=2; w.samples=512; w.callback=audio_cb;
  adev=SDL_OpenAudioDevice(NULL,0,&w,&g,0); SDL_PauseAudioDevice(adev,0);

  /* load two tracks if provided */
  if(argc>=3){ long n; int sr; int16_t*p=decode_wav(argv[1],&n,&sr); if(p){lane[0].pcm=p;lane[0].n=n;lane[0].rate=sr;lane[0].vol=0.9f;lane[0].bpm_mul=1.0f;lane[0].playing=0; snprintf(lane[0].title,sizeof lane[0].title,"Instrumental"); lane[0].bpm=120; } 
    p=decode_wav(argv[2],&n,&sr); if(p){lane[1].pcm=p;lane[1].n=n;lane[1].rate=sr;lane[1].vol=0.9f;lane[1].bpm_mul=1.0f;lane[1].playing=0; snprintf(lane[1].title,sizeof lane[1].title,"Acapella"); lane[1].bpm=120; } }
  else { /* demo: silence */ for(int d=0;d<2;d++){lane[d].pcm=calloc(OUTSR*4,2); lane[d].n=OUTSR*4; lane[d].rate=OUTSR; lane[d].vol=0.9f; lane[d].bpm_mul=1.0f; snprintf(lane[d].title,sizeof lane[d].title,d==0?"Instrumental":"Acapella"); lane[d].bpm=120;} }

  int tph=-1,uid=0; sceUserServiceGetInitialUser(&uid); tph=scePadGetHandle(uid,0,0); if(tph<0) tph=scePadOpen(uid,0,0,NULL);
  int running=1; SDL_Event e;
  while(running){
    while(SDL_PollEvent(&e)){ if(e.type==SDL_QUIT)running=0; }
    OrbisPadData pd; memset(&pd,0,sizeof pd); if(tph>=0) scePadReadState(tph,&pd);
    static int pu=0,pd_=0,pl=0,pr=0,pxb=0,po=0;
    if((pd.buttons&ORBIS_PAD_BUTTON_UP)&&!pu){ lane[0].bpm_mul=clampf(lane[0].bpm_mul+0.01f,0.4f,2.5f); pu=1;} if(!(pd.buttons&ORBIS_PAD_BUTTON_UP))pu=0;
    if((pd.buttons&ORBIS_PAD_BUTTON_DOWN)&&!pd_){ lane[0].bpm_mul=clampf(lane[0].bpm_mul-0.01f,0.4f,2.5f); pd_=1;} if(!(pd.buttons&ORBIS_PAD_BUTTON_DOWN))pd_=0;
    if((pd.buttons&ORBIS_PAD_BUTTON_LEFT)&&!pl){ lane[1].bpm_mul=clampf(lane[1].bpm_mul-0.01f,0.4f,2.5f); pl=1;} if(!(pd.buttons&ORBIS_PAD_BUTTON_LEFT))pl=0;
    if((pd.buttons&ORBIS_PAD_BUTTON_RIGHT)&&!pr){ lane[1].bpm_mul=clampf(lane[1].bpm_mul+0.01f,0.4f,2.5f); pr=1;} if(!(pd.buttons&ORBIS_PAD_BUTTON_RIGHT))pr=0;
    if((pd.buttons&ORBIS_PAD_BUTTON_CROSS)&&!pxb){ lane[0].playing=!lane[0].playing; lane[1].playing=lane[0].playing; pxb=1;} if(!(pd.buttons&ORBIS_PAD_BUTTON_CROSS))pxb=0;
    if((pd.buttons&ORBIS_PAD_BUTTON_CIRCLE)&&!po){ master_vol=master_vol>0.5f?0.3f:0.85f; po=1;} if(!(pd.buttons&ORBIS_PAD_BUTTON_CIRCLE))po=0;

    /* render */
    memcpy(T,bgb,W*H*4);
    /* top bar */
    rect(0,0,W,60,C_PANEL,1); text(F_TITLE,20,18,"MASHUP PoC - FL style",C_ORANGE,1,0,0);
    text(F_CAP,W-400,22,"X play/pause  Dpad BPM  (PoC)",C_DIM,1,0,0);
    /* channel rack (left) */
    chan_strip(0,20,80,260,980); chan_strip(1,300,80,260,980);
    /* center waveforms */
    for(int d=0;d<2;d++){
      float wy=80+d*500; rrect(580,wy,900,460,6,C_PANEL,1,0);
      text(F_LBL,596,wy+8,d==0?"INSTRUMENTAL":"ACAPELLA",ACC[d],1,0,0);
      /* simple waveform: draw pos line */
      float posf=(float)(lane[d].pos/lane[d].n); if(posf<0)posf=0; if(posf>1)posf=1;
      line(580+posf*900,wy,580+posf*900,wy+460,2,ACC[d],1);
    }
    /* mixer (right) */
    rrect(1500,80,380,980,6,C_PANEL,1,0); text(F_TITLE,1520,92,"MIXER",C_ORANGE,1,0,0);
    for(int d=0;d<2;d++){ float mx=1520+d*150; text(F_CAP,mx,120,d==0?"INST":"ACAP",ACC[d],1,0,0); fader(mx,140,40,700,lane[d].vol,ACC[d]); }
    text(F_CAP,1740,120,"MASTER",C_TEXT,1,0,0); fader(1740,140,40,700,master_vol,C_ORANGE);
    /* bottom status */
    rect(0,H-40,W,40,C_PANEL,1);
    char st[128]; snprintf(st,sizeof st,"INST %.0f BPM  |  ACAP %.0f BPM  |  %s",lane[0].bpm*lane[0].bpm_mul,lane[1].bpm*lane[1].bpm_mul,lane[0].playing?"PLAYING":"STOPPED");
    text(F_LBL,20,H-26,st,C_DIM,1,0,0);

    memcpy(fb,T,W*H*4); SDL_UpdateWindowSurface(win);
  }
  SDL_PauseAudioDevice(adev,1); SDL_CloseAudioDevice(adev); SDL_DestroyWindow(win); SDL_Quit();
  return 0; }
