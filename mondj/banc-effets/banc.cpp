// banc d'essai hors ligne : applique un BEAT FX au son de test, comme dans les enregistrements VDJ
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <vector>
#include <string>
#include "../../src/effects/backends/builtin/mondjbeatfxdsp.h"
static std::vector<float> readWav(const char* p, int& sr){
  FILE* f=fopen(p,"rb"); if(!f){perror(p);exit(1);} 
  char hdr[44]; fread(hdr,1,44,f); sr=*(int*)(hdr+24);
  std::vector<int16_t> s; int16_t b[4096]; size_t n;
  while((n=fread(b,2,4096,f))>0) s.insert(s.end(),b,b+n);
  fclose(f); std::vector<float> o(s.size()); for(size_t i=0;i<s.size();++i)o[i]=s[i]/32768.0f; return o;}
static void writeWav(const char* p,const std::vector<float>& x,int sr){
  FILE* f=fopen(p,"wb"); int32_t dl=x.size()*2; int32_t rl=36+dl; int16_t ch=2,bps=16,fmt=1,ba=4; int32_t br=sr*4,fl=16;
  fwrite("RIFF",1,4,f);fwrite(&rl,4,1,f);fwrite("WAVEfmt ",1,8,f);fwrite(&fl,4,1,f);fwrite(&fmt,2,1,f);fwrite(&ch,2,1,f);
  fwrite(&sr,4,1,f);fwrite(&br,4,1,f);fwrite(&ba,2,1,f);fwrite(&bps,2,1,f);fwrite("data",1,4,f);fwrite(&dl,4,1,f);
  for(float v:x){ float c=v>1?1:(v<-1?-1:v); int16_t s=(int16_t)(c*32767); fwrite(&s,2,1,f);} fclose(f);}
int main(int argc,char**argv){
  // run <in.wav> <out.wav> <mode> <beats> <level> [onSec] [offSec] [levelRampSec:from:to]
  int sr; auto x=readWav(argv[1],sr); int mode=atoi(argv[3]); double beats=atof(argv[4]); double level=atof(argv[5]);
  double on= argc>6?atof(argv[6]):0, off= argc>7?atof(argv[7]):1e9;
  double r0=-1,r1=-1,l0=0,l1=0; if(argc>8) sscanf(argv[8],"%lf:%lf:%lf:%lf",&r0,&r1,&l0,&l1);
  mondjfx::BeatFx fx; fx.init(sr); if(getenv("EG")) fx.kEnigmaGain=atof(getenv("EG")); if(getenv("SB")) fx.kSpiralBoost=atof(getenv("SB"));
  const double beatSec=60.0/128.0; std::vector<float> y(x.size());
  const int B=512; size_t frames=x.size()/2; bool active=false;
  for(size_t f0=0;f0<frames;f0+=B){ int n=std::min<size_t>(B,frames-f0); double t=f0/(double)sr;
    bool want = t>=on && t<off; active=want;
    double L=level; if(r0>=0){ if(t<r0)L=l0; else if(t>r1)L=l1; else L=l0+(l1-l0)*(t-r0)/(r1-r0);} 
    fx.process(&x[2*f0],&y[2*f0],n,mode,beats,L,beatSec,t/beatSec,active); }
  writeWav(argv[2],y,sr); return 0; }
