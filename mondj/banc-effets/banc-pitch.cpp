#include "/home/claude/ddj1000-box/src/effects/backends/builtin/mondjpitchdsp.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <chrono>
// ancien moteur
struct Old{ std::vector<float> b[2]; int w=0; double ph=0,W; void init(double sr){W=.06*sr; for(auto&x:b)x.assign(19200,0);} 
 float rd(int c,double d){double p=w-d; double f=floor(p); int i=((int)f%19200+19200)%19200; return b[c][i]+(p-f)*(b[c][(i+1)%19200]-b[c][i]);}
 void process(const float*in,float*o,int n,double r){for(int i=0;i<n;i++){b[0][w]=in[2*i];b[1][w]=in[2*i+1]; ph-=(r-1)/W; ph-=floor(ph); double q=ph+.5; q-=floor(q); double g=pow(sin(M_PI*ph),2); for(int c=0;c<2;c++)o[2*i+c]=g*rd(c,1+ph*W)+(1-g)*rd(c,1+q*W); w=(w+1)%19200;}}};
int main(int c,char**v){ // in.f32 out.f32 semis old|new [ramp]
 FILE*f=fopen(v[1],"rb");fseek(f,0,2);long n=ftell(f)/8;rewind(f);std::vector<float>x(2*n),y(2*n);fread(x.data(),8,n,f);fclose(f);
 double st=atof(v[3]); bool old=!strcmp(v[4],"old"); bool ramp=c>5; Old o;o.init(44100); mondjfx::PitchDsp p;p.init(44100); if(getenv("KA"))p.kAttack=atof(getenv("KA"));
 if(getenv("AV"))p.kAvance=atof(getenv("AV")); if(getenv("ZO"))p.kZone=atof(getenv("ZO")); if(getenv("SE"))p.kSeuil=atof(getenv("SE")); auto t0=std::chrono::steady_clock::now(); double worst=0;
 for(long i=0;i<n;i+=256){int m=std::min(256L,n-i); double s=st; if(ramp){double t=i/44100.; s=st*sin(t*0.8);} double r=pow(2,s/12);
  auto a=std::chrono::steady_clock::now(); if(old)o.process(&x[2*i],&y[2*i],m,r); else p.process(&x[2*i],&y[2*i],m,r);
  worst=std::max(worst,std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-a).count());}
 double T=std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count();
 fprintf(stderr,"cpu %.3f%% pire bloc %.0f us (sur 5805) raccords/s %.1f\n",100*T/(n/44100.),worst,p.splices()/(n/44100.));
 f=fopen(v[2],"wb");fwrite(y.data(),8,n,f);fclose(f);}
