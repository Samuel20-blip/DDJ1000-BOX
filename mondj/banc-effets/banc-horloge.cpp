#include <cstdio>
#include "/home/claude/ddj1000-box/src/effects/backends/builtin/mondjbeatfxdsp.h"
int main(){double fpb=44100*60./124;double w=0,mr=9,Mr=0,mj=0;int n=0;for(double a:{.5,1.,2.,4.,8.,16.})for(double b:{.5,1.,2.,4.,8.,16.})if(a!=b)for(double t=.13;t<16;t+=.37){mondjfx::CycleClock c;double p=0;double last=0,st=0;for(double pos=3.95;pos<80;pos+=1/fpb*16){double be=pos<4+t?a:b;c.next(pos,be,fpb/16,true);double v=c.count;if(pos>3.96){st=(v-last)*fpb/16*be;if(pos>4+t&&pos<4+t+3*b){mr=std::min(mr,st);Mr=std::max(Mr,st);}mj=std::max(mj,(v-last)*be*fpb/16);}last=v;}
 double e=c.count-(80-1/fpb*16-4)/b;e-=std::round(e);w=std::max(w,std::abs(e)*b);n++;}
 printf("%d changements : ecart final max %.5f temps ; vitesse pendant le raccord %.2f a %.2f x\n",n,w,mr,Mr);
 for(double b:{.0625,.25,.5,1.,2.,4.,8.,16.,32.}){double o=std::clamp(8*std::sqrt(b),2.,48.);printf("BEAT %g -> %g | ",b,2*std::max(1.,std::round(.5*o)));}puts("");}
