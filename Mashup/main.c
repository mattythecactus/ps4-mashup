/* BANGERSnMASHED - FL-Studio-styled mashup PoC for PS4 (OpenOrbis + SDL2) */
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
#define DR_MP3_IMPLEMENTATION
#include "dr_mp3.h"
#define DR_WAV_IMPLEMENTATION
#include "dr_wav.h"
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
int stb_vorbis_decode_filename(const char *filename, int *channels, int *sample_rate, short **output);

#define W 1920
#define H 1080
#define OUTSR 48000
#define PI 3.14159265f
#define ASSETS "/app0/assets/"

/* ---------- FL palette ---------- */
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
#define C_YELLOW 0xFFD700
#define C_PSBLUE 0x003791
static const uint32_t ACC[2]={0xFF8C00,0x4A9EFF};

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
static uint32_t mixf(uint32_t a,uint32_t b,float t){ t=clampf(t,0,1);
  int r=(int)(((a>>16)&255)*(1-t)+((b>>16)&255)*t),g=(int)(((a>>8)&255)*(1-t)+((b>>8)&255)*t),bb=(int)((a&255)*(1-t)+(b&255)*t); return (r<<16)|(g<<8)|bb; }

/* ---------- fonts ---------- */
typedef struct { unsigned char*bmp; int w,h,xo,yo; float adv; } Glyph;
typedef struct { Glyph g[96]; float tabw; } Font;
enum { F_CAP,F_LBL,F_BODY,F_TITLE,F_MID,F_BIG,F_HERO,NF };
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
  font_bake(&fonts[F_TITLE],&s,23); font_bake(&fonts[F_MID],&s,30); font_bake(&fonts[F_BIG],&s,50); font_bake(&fonts[F_HERO],&s,72); }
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
typedef struct { int16_t*pcm; long n; int rate; char title[64]; float bpm; double pos; int playing; float vol; float bpm_mul; int keylock;
  float*wmin,*wmax; int nw; float vu,vuh; } Lane;
static Lane lane[2];
static SDL_AudioDeviceID adev;
static float master_vol=0.85f; static float xf=0.0f;
static int16_t*decode(const char*path,long*n,int*sr){
  /* try WAV */
  FILE*f=fopen(path,"rb");
  if(f){ char h[12]; if(fread(h,1,12,f)==12 && !memcmp(h,"RIFF",4) && !memcmp(h+8,"WAVE",4)){
      int16_t*pcm=0; long frames=0; int rate=0,chans=0; int ok=1;
      while(1){ char ch[8]; if(fread(ch,1,8,f)!=8)break; uint32_t sz; memcpy(&sz,ch+4,4);
        if(!memcmp(ch,"fmt ",4)){ uint16_t fmt,cb; fread(&fmt,2,1,f); fread(&cb,2,1,f); fread(&rate,4,1,f); fseek(f,4,SEEK_CUR); fread(&cb,2,1,f); fread(&fmt,2,1,f);
          if(fmt!=1)ok=0; chans=cb; }
        else if(!memcmp(ch,"data",4)){ long nf=sz/(chans*2); if(rate==0){ok=0;break;}
          pcm=malloc(sz); if(fread(pcm,1,sz,f)!=sz){} frames=nf; }
        else fseek(f,sz,SEEK_CUR); if(sz&1)fseek(f,1,SEEK_CUR); }
      fclose(f);
      if(ok&&pcm&&frames>0){ *n=frames; *sr=rate;
        if(chans==1){ int16_t*p=malloc(frames*2*2); for(long i=0;i<frames;i++){p[i*2]=pcm[i];p[i*2+1]=pcm[i];} free(pcm); pcm=p; }
        return pcm; }
      if(pcm)free(pcm);
    } else fclose(f); }
  /* try MP3 */
  { drmp3 mp3; if(drmp3_init_file(&mp3,path,NULL)){ uint64_t fc=drmp3_get_pcm_frame_count(&mp3);
      int16_t*pcm=malloc(fc*2*2); drmp3_read_pcm_frames_s16(&mp3,fc,pcm); int r=mp3.sampleRate; drmp3_uninit(&mp3);
      *n=fc; *sr=r; return pcm; } }
  return 0; }

static void build_waveform(Lane*ln){ if(!ln->pcm||ln->n<2)return; int cols=900; ln->nw=cols; ln->wmin=malloc(cols*sizeof(float)); ln->wmax=malloc(cols*sizeof(float));
  for(int c=0;c<cols;c++){ long s=(long)c*ln->n/cols; long e=(long)(c+1)*ln->n/cols; if(e>s+1){ e=s+1; } if(e>ln->n)e=ln->n;
    float mn=0,mx=0; for(long i=s;i<e && i<ln->n-1;i++){ float v=(ln->pcm[i*2]+ln->pcm[i*2+1])*0.5f/32768.0f; if(v<mn)mn=v; if(v>mx)mx=v; }
    ln->wmin[c]=mn; ln->wmax[c]=mx; } }
static float splash_audio[OUTSR*10*2];
static void gen_splash_audio(void){
  /* 0-4s: low hum + strike at 3s; 4-10s: DnB remix sting (GTA SA/V vibe) */
  for(int i=0;i<OUTSR*10;i++){
    float t=i/(float)OUTSR; float l=0,r=0;
    if(t<4.0f){
      l=r=0.06f*sinf(2*PI*55*t)*expf(-t*0.2f);
      /* strike at 3.0s */
      if(t>=2.9f && t<3.2f){ float p=t-2.9f; l=r+=0.5f*sinf(2*PI*880*p)*expf(-p*8); }
    } else {
      float bt=t-4.0f;
      /* DnB breakbeat ~174 BPM */
      float bpm=174.0f; float beatlen=60.0f/bpm; float phase=fmodf(bt,beatlen);
      /* kick on 1 and 3 */
      int beatidx=(int)(bt/beatlen);
      if((beatidx%2==0) && phase<0.08f){ float p=phase; l=r+=0.7f*sinf(2*PI*60*p)*expf(-p*20); }
      /* snare on 2 and 4 */
      if((beatidx%2==1) && phase<0.06f){ float p=phase; l=r+=0.5f*((float)rand()/RAND_MAX*2-1)*expf(-p*25); }
      /* hi-hat 16ths */
      float hhphase=fmodf(bt,beatlen/4.0f);
      if(hhphase<0.03f){ float p=hhphase; l=r+=0.25f*((float)rand()/RAND_MAX*2-1)*expf(-p*40); }
      /* heavy 808 bass */
      float bassf=55.0f; l+=0.4f*sinf(2*PI*bassf*bt)*expf(-fmodf(bt,beatlen)*3); r+=0.4f*sinf(2*PI*bassf*bt)*expf(-fmodf(bt,beatlen)*3);
      /* synth stab (GTA-ish) every 2 beats */
      float stabphase=fmodf(bt,beatlen*2);
      if(stabphase<0.15f){ float p=stabphase; float stab=0.3f*(sinf(2*PI*440*p)+sinf(2*PI*554.37*p))*0.5f*expf(-p*5); l+=stab; r+=stab; }
      float env=clampf((t-4.0f)*4,0,1)*clampf((10.0f-t)*4,0,1);
      l*=env; r*=env;
    }
    splash_audio[i*2]=l; splash_audio[i*2+1]=r; } }

static int16_t splash_pcm[OUTSR*10*2];
static void splash_to_pcm(void){ for(int i=0;i<OUTSR*10*2;i++) splash_pcm[i]=(int16_t)(clampf(splash_audio[i],-1,1)*16000); }
static int playing_splash=1; static double splash_pos=0;
static void audio_cb(void*u,Uint8*st,int len){ (void)u; int16_t*o=(int16_t*)st; int n=len/4;
  for(int i=0;i<n;i++){ float L=0,R=0;
    if(playing_splash){ if(splash_pos<OUTSR*10){ L=splash_audio[(int)splash_pos*2]; R=splash_audio[(int)splash_pos*2+1]; splash_pos+=1.0; } }
    else {
      /* sidechain: measure acapella envelope for ducking */
      static float sc_env=0;
      /* crossfader = dominant % (balance), not volume, not transition:
         both tracks full at center; dominant stays full, other fades to 0 */
      float ga = (xf<=0)?1.0f:(1.0f-xf);
      float gb = (xf>=0)?1.0f:(1.0f+xf);
      for(int d=0;d<2;d++){ Lane*ln=&lane[d]; if(!ln->pcm||!ln->playing)continue;
        double step=ln->bpm_mul*ln->rate/(double)OUTSR;
        long p=(long)ln->pos; if(p>=0&&p<ln->n-1){ float f=(float)(ln->pos-p); int16_t*s=&ln->pcm[p*2];
          float l=(s[0]+(s[2]-s[0])*f)*(1/32768.0f); float r=(s[1]+(s[3]-s[1])*f)*(1/32768.0f);
          if(d==1){ float pk=fmaxf(fabsf(l),fabsf(r)); sc_env=sc_env*0.995f+pk*0.005f; }
          float gain=(d==0)?(1.0f-clampf(sc_env*2.5f,0,0.6f)):1.0f;
          float cg=(d==0)?ga:gb;
          L+=l*ln->vol*gain*cg; R+=r*ln->vol*gain*cg; }
        ln->pos+=step; if(ln->pos>=ln->n-1){ln->pos=ln->n-1;ln->playing=0;} if(ln->pos<0)ln->pos=0; ln->vu=fmaxf(ln->vu*0.99f, fmaxf(fabsf(L),fabsf(R))); } }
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
  rrect(x+8,y+32,40,22,4,ln->vol>0?C_GREEN:C_RED,1,0); text(F_CAP,x+14,y+37,ln->vol>0?"ON":"MUTE",C_BG,1,0,0);
  text(F_CAP,x+8,y+62,"VOL",C_DIM,1,0,0); fader(x+8,y+78,20,h-120,ln->vol,col);
  char b[32]; snprintf(b,sizeof b,"%.0f",ln->bpm*ln->bpm_mul); text(F_MID,x+40,y+62,b,col,1,1,0);
  text(F_CAP,x+40,y+92,"BPM",C_DIM,1,0,0);
  text(F_CAP,x+8,y+h-40,ln->keylock?"KEYLOCK ON":"VINYL (pitch follows)",ln->keylock?C_GREEN:C_DIM,1,0,0); }
static void scan_dir(const char*dir,int src,int depth);
static void scan_dir(const char*dir,int src,int depth){
  if(depth>4)return; DIR*dd=opendir(dir); if(!dd)return; struct dirent*e;
  while((e=readdir(dd))){ char p[512]; snprintf(p,sizeof p,"%s/%s",dir,e->d_name);
    struct stat st; if(stat(p,&st)!=0)continue; if(S_ISDIR(st.st_mode)){ if(e->d_name[0]!='.') scan_dir(p,src,depth+1); }
    else { const char*ext=strrchr(e->d_name,'.'); if(ext&&(!strcasecmp(ext,".mp3")||!strcasecmp(ext,".wav")||!strcasecmp(ext,".ogg"))){
      long n; int sr; int16_t*pcm=decode(p,&n,&sr); if(pcm){ /* store as track option - simplified: just load into first empty lane */
        /* for PoC: auto-load first two audio files found into the two lanes */
        if(!lane[0].pcm){ lane[0].pcm=pcm; lane[0].n=n; lane[0].rate=sr; lane[0].vol=0.9f; lane[0].bpm_mul=1.0f; lane[0].playing=0; lane[0].keylock=1; lane[0].bpm=120; snprintf(lane[0].title,sizeof lane[0].title,"%s",e->d_name); build_waveform(&lane[0]); }
        else if(!lane[1].pcm){ lane[1].pcm=pcm; lane[1].n=n; lane[1].rate=sr; lane[1].vol=0.9f; lane[1].bpm_mul=1.0f; lane[1].playing=0; lane[1].keylock=1; lane[1].bpm=120; snprintf(lane[1].title,sizeof lane[1].title,"%s",e->d_name); build_waveform(&lane[1]); }
        else free(pcm); } } } }
  closedir(dd); }

/* ---------- splash ---------- */
static double splash_t=0; static int in_splash=1;
static void draw_splash(double t){
  /* background gradient */
  for(int y=0;y<H;y++){ uint32_t c=(uint32_t)(0x060608 + (int)(y*0.03)); for(int x=0;x<W;x++) T[y*W+x]=c; }
  if(t<4.0){
    /* PS4 logo + jailbreak "stikethru" animation */
    float p=t/4.0f;
    /* PS4 logo text */
    float a1=clampf(p*2.5f,0,1);
    text_c(F_HERO,W/2,H/2-40,"PLAYSTATION 4",C_PSBLUE,a1,0,2);
    /* stikethru: red strike-through line sweeps across at t=1.5s */
    if(t>1.5f){
      float sp=clampf((t-1.5f)*2.0f,0,1);
      int lx=(int)(W/2-400), rx=(int)(W/2-400+800*sp);
      line(lx,H/2-40,rx,H/2-40,6,C_RED,1);
      /* second line for thickness */
      line(lx,H/2-34,rx,H/2-34,4,C_RED,0.7f);
    }
    /* rewrite text after strike (t>2.2s) */
    if(t>2.2f){
      float a2=clampf((t-2.2f)*3,0,1);
      /* cross out "PLAYSTATION 4" fully by red overlay */
      rect(W/2-420,H/2-90,840,120,C_RED,0.18f*a2);
      text_c(F_HERO,W/2,H/2-40,"JAILBROKEN PS4",C_RED,a2,0,2);
    }
    if(t>3.0f){
      float a3=clampf((t-3.0f)*2,0,1);
      text_c(F_BIG,W/2,H/2+80,"FUUUUUUUUUUUUUUCK YEAH!!",C_ORANGE,a3,0,2);
    }
    /* scanline flicker */
    if((int)(t*20)%2==0){ rect(0,0,W,H,C_RED,0.02f); }
  } else {
    /* App splash: artist theme, 6s */
    float p=(t-4.0)/6.0f;
    float pulse=0.5f+0.5f*sinf(t*4.0f);
    for(int i=0;i<10;i++){ float a=i*PI/5+t*0.7f; int x=(int)(W/2+cosf(a)*320*pulse); int y=(int)(H/2+sinf(a)*220*pulse);
      circle(x,y,40+i*6,C_ORANGE,0.12f*(1-p*0.5f),0); }
    text_c(F_HERO,W/2,H/2-90,"BANGERS",C_ORANGE,clampf(p*4,0,1),0,2);
    text_c(F_HERO,W/2,H/2+0,"n MASHED",C_TEXT,clampf(p*4-0.2f,0,1),0,2);
    const char*arts[]={"Deadmau5","Skrillex","David Guetta","Mashd N Kutcher"};
    for(int i=0;i<4;i++){ float a=clampf(p*5-i*0.4f,0,1); text_c(F_TITLE,W/2,H/2+130+i*34,arts[i],C_DIM,a,0,1); }
    if(p>0.7f) text_c(F_CAP,W/2,H-50,"Loading tracks...",C_DIM,clampf((p-0.7f)*4,0,1),0,0);
    /* progress bar */
    rrect(W/2-200,H-30,400,6,3,C_LINE,1,0);
    rrect(W/2-200,H-30,400*p,6,3,C_ORANGE,1,0);
  }
}

/* ---------- main ---------- */
int main(int argc,char**argv){
  (void)argc;(void)argv;
  gen_splash_audio();
  if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO)<0) return 1;
  SDL_Window*win=SDL_CreateWindow("BANGERSnMASHED",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,W,H,0);
  SDL_Surface*surf=SDL_GetWindowSurface(win);
  fb=(uint32_t*)surf->pixels; T=malloc(W*H*4); bgb=malloc(W*H*4);
  for(int i=0;i<W*H;i++)bgb[i]=C_BG;
  fonts_init();
  SDL_AudioSpec w={0},g; w.freq=OUTSR; w.format=AUDIO_S16SYS; w.channels=2; w.samples=512; w.callback=audio_cb;
  adev=SDL_OpenAudioDevice(NULL,0,&w,&g,0); SDL_PauseAudioDevice(adev,0);

  /* auto-scan USB + internal for tracks */
  scan_dir("/mnt/usb0",2,0); scan_dir("/data",1,0);
  /* fallback demo */
  if(!lane[0].pcm){ for(int d=0;d<2;d++){lane[d].pcm=calloc(OUTSR*4,2); lane[d].n=OUTSR*4; lane[d].rate=OUTSR; lane[d].vol=0.9f; lane[d].bpm_mul=1.0f; lane[d].keylock=1; snprintf(lane[d].title,sizeof lane[d].title,d==0?"Instrumental":"Acapella"); lane[d].bpm=120; build_waveform(&lane[d]);} }

  int tph=-1,uid=0; sceUserServiceGetInitialUser(&uid); tph=scePadGetHandle(uid,0,0); if(tph<0) tph=scePadOpen(uid,0,0,NULL);
  int running=1; SDL_Event e; uint32_t t0=SDL_GetTicks();
  int splash_done=0;
  while(running){
    while(SDL_PollEvent(&e)){ if(e.type==SDL_QUIT)running=0; }
    OrbisPadData pd; memset(&pd,0,sizeof pd); if(tph>=0) scePadReadState(tph,&pd);
    static int pu=0,pd_=0,pl=0,pr=0,pxb=0,po=0,pk0=0,pk1=0,ps1=0,ps2=0;
    double now=(SDL_GetTicks()-t0)/1000.0;
    if(in_splash){ if(now>=10.0){ in_splash=0; playing_splash=0; splash_pos=0; } }
    else {
      /* D-pad: L/R pause individual tracks; U/D adjust crossfader (dominant %) */
      if((pd.buttons&ORBIS_PAD_BUTTON_LEFT)&&!pl){ lane[0].playing=!lane[0].playing; pl=1;} if(!(pd.buttons&ORBIS_PAD_BUTTON_LEFT))pl=0;
      if((pd.buttons&ORBIS_PAD_BUTTON_RIGHT)&&!pr){ lane[1].playing=!lane[1].playing; pr=1;} if(!(pd.buttons&ORBIS_PAD_BUTTON_RIGHT))pr=0;
      if((pd.buttons&ORBIS_PAD_BUTTON_UP)&&!pu){ xf=clampf(xf-0.05f,-1,1); pu=1;} if(!(pd.buttons&ORBIS_PAD_BUTTON_UP))pu=0;
      if((pd.buttons&ORBIS_PAD_BUTTON_DOWN)&&!pd_){ xf=clampf(xf+0.05f,-1,1); pd_=1;} if(!(pd.buttons&ORBIS_PAD_BUTTON_DOWN))pd_=0;
      /* L-stick horizontal: fine crossfader */
      if(pd.leftStick.x!=0){ xf=clampf(xf+pd.leftStick.x/32768.0f*0.01f,-1,1); }
      if((pd.buttons&ORBIS_PAD_BUTTON_CROSS)&&!pxb){ lane[0].playing=!lane[0].playing; lane[1].playing=lane[0].playing; pxb=1;} if(!(pd.buttons&ORBIS_PAD_BUTTON_CROSS))pxb=0;
      if((pd.buttons&ORBIS_PAD_BUTTON_CIRCLE)&&!po){ master_vol=master_vol>0.5f?0.3f:0.85f; po=1;} if(!(pd.buttons&ORBIS_PAD_BUTTON_CIRCLE))po=0;
      if((pd.buttons&ORBIS_PAD_BUTTON_TRIANGLE)&&!pk0){ lane[0].keylock=!lane[0].keylock; pk0=1;} if(!(pd.buttons&ORBIS_PAD_BUTTON_TRIANGLE))pk0=0;
      if((pd.buttons&ORBIS_PAD_BUTTON_SQUARE)&&!pk1){ lane[1].keylock=!lane[1].keylock; pk1=1;} if(!(pd.buttons&ORBIS_PAD_BUTTON_SQUARE))pk1=0;
      /* controller light bar: color by crossfader dominance */
      if(tph>=0){ OrbisPadColor lc; float w1=(xf<=0)?1.0f:(1.0f-xf); float w2=(xf>=0)?1.0f:(1.0f+xf);
        lc.r=(uint8_t)(255*(0.9f*w1+0.2f*w2)); lc.g=(uint8_t)(120*(w1*w2)); lc.b=(uint8_t)(255*(0.9f*w2+0.2f*w1));
        scePadSetLightBar(tph,&lc); }
      /* beat rumble on kick */
      static int beat_prev=0; int beat_now=0;
      if(lane[0].playing&&lane[0].bpm>0){ double b=floor((lane[0].pos/lane[0].rate)*lane[0].bpm/60.0); if((int)b!=beat_prev){ beat_prev=(int)b; beat_now=1; } }
      if(tph>=0){ OrbisPadVibeParam vp; memset(&vp,0,sizeof vp); if(beat_now){ vp.smMotor=80; vp.lgMotor=120; } scePadSetVibration(tph,&vp); }
      /* Sync 1: match track2 bpm to track1 (L1 button) */
      if((pd.buttons&ORBIS_PAD_BUTTON_L1)&&!ps1){ lane[1].bpm_mul=lane[0].bpm_mul; ps1=1;} if(!(pd.buttons&ORBIS_PAD_BUTTON_L1))ps1=0;
      /* Sync 2: match track1 bpm to track2 (R1 button) */
      if((pd.buttons&ORBIS_PAD_BUTTON_R1)&&!ps2){ lane[0].bpm_mul=lane[1].bpm_mul; ps2=1;} if(!(pd.buttons&ORBIS_PAD_BUTTON_R1))ps2=0;
      /* crossfader via left analog stick horizontal */
      if(pd.leftStick.x!=0){ xf=clampf(xf+pd.leftStick.x/32768.0f*0.02f,-1,1); }
    }

    /* render */
    memcpy(T,bgb,W*H*4);
    if(in_splash){ draw_splash(now); }
    else {
      /* top bar */
      rect(0,0,W,60,C_PANEL,1); text(F_TITLE,20,18,"BANGERSnMASHED",C_ORANGE,1,0,0);
      text(F_CAP,W-520,22,"X play/pause both  L/R pause 1/2  U/D crossfader  L1/R1 sync  Tri/Sq keylock",C_DIM,1,0,0);
      /* channel rack */
      chan_strip(0,20,80,260,980); chan_strip(1,300,80,260,980);
      /* center waveforms */
      for(int d=0;d<2;d++){
        float wy=80+d*500; rrect(580,wy,900,460,6,C_PANEL,1,0);
        text(F_LBL,596,wy+8,d==0?"INSTRUMENTAL":"ACAPELLA",ACC[d],1,0,0);
        /* waveform */
        if(lane[d].wmin){ for(int c=0;c<900;c++){ float mn=lane[d].wmin[c], mx=lane[d].wmax[c];
          int y1=(int)(wy+230 - mx*200); int y2=(int)(wy+230 - mn*200);
          if(y1>wy+455)y1=wy+455; if(y2>wy+455)y2=wy+455; if(y1<wy+5)y1=wy+5; if(y2<wy+5)y2=wy+5;
          if(y2<y1){int t2=y1;y1=y2;y2=t2;}
          for(int y=y1;y<=y2;y++) if(y>=0&&y<H) px(580+c,y,ACC[d],0.55f); } }
        /* playhead */
        float posf=(float)(lane[d].pos/lane[d].n); if(posf<0)posf=0; if(posf>1)posf=1;
        line(580+posf*900,wy,580+posf*900,wy+460,2,C_TEXT,1);
      }
      /* mixer */
      rrect(1500,80,380,980,6,C_PANEL,1,0); text(F_TITLE,1520,92,"MIXER",C_ORANGE,1,0,0);
      for(int d=0;d<2;d++){ float mx=1520+d*150; text(F_CAP,mx,120,d==0?"INST":"ACAP",ACC[d],1,0,0); fader(mx,140,40,700,lane[d].vol,ACC[d]); }
      text(F_CAP,1740,120,"MASTER",C_TEXT,1,0,0); fader(1740,140,40,700,master_vol,C_ORANGE);
      /* crossfader */
      text(F_CAP,1520,860,"CROSSFADER (L-stick X)",C_DIM,1,0,0);
      rrect(1520,880,340,24,4,C_PANEL2,1,0);
      float cxp=1520+170+xf*150; rrect(cxp-8,876,16,32,4,C_ORANGE,1,0);
      text(F_CAP,1520,910,"A",ACC[0],1,0,0); text(F_CAP,1840,910,"B",ACC[1],1,0,0);
      /* VU meters */
      text(F_CAP,1520,940,"VU",C_DIM,1,0,0);
      for(int d=0;d<2;d++){ float v=lane[d].vu; if(v>1)v=1; rrect(1520+d*60,960,50,8,2,C_PANEL2,1,0); rrect(1520+d*60,960,50*v,8,2,ACC[d],1,0); }
      /* bottom status */
      rect(0,H-40,W,40,C_PANEL,1);
      char st[200]; snprintf(st,sizeof st,"INST %.0f BPM (%s)  |  ACAP %.0f BPM (%s)  |  XF %.2f  |  %s",lane[0].bpm*lane[0].bpm_mul,lane[0].keylock?"KL":"VINYL",lane[1].bpm*lane[1].bpm_mul,lane[1].keylock?"KL":"VINYL",xf,lane[0].playing?"PLAYING":"STOPPED");
      text(F_LBL,20,H-26,st,C_DIM,1,0,0); }

    memcpy(fb,T,W*H*4); SDL_UpdateWindowSurface(win);
  }
  SDL_PauseAudioDevice(adev,1); SDL_CloseAudioDevice(adev); SDL_DestroyWindow(win); SDL_Quit();
  return 0; }