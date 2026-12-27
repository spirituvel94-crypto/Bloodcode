#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
#include <algorithm>

namespace pl {
static const int NP=24, NPRE=32;
static const char* NAMES[NP]={"FM","Ratio","Feedback","Chaos","Rate","Gate","Stutter","Pattern","Sweep","Jump","Crush","Metal",
 "Texture","Drone","Cutoff","Reso","Drive","Delay","Dly Time","Repeats","Reverb","Size","Width","Output"};
struct Preset{const char* name; const char* v;};
// one digit (0-9) per knob, Output excluded
static const Preset P[NPRE]={
 {"Black Leg","54354655432337447323576"},{"Vein Splitter","76463563743224558433457"},{"Coma Signal","63275472324455456544678"},{"Red Static","45557664226273658234345"},
 {"Skull Modem","87484776564332566522367"},{"Arterial Gate","55263303231133637434246"},{"Meat Grinder","98765554445564449323346"},{"Sinister Drip","34344461823246455655788"},
 {"Iron Insects","67577894442823657423457"},{"Ritual Error","76663585764545456645789"},{"Clot Machine","82353638252142348333235"},{"Night Parasite","43274452935456545756889"},
 {"Data Carnage","89896786578533557432368"},{"Bone Radio","35445565313375476544567"},{"Scarlet Riser","54353562922234557655678"},{"Demon Morse","24235816192011738542356"},
 {"Flesh Circuit","77564674446642457423456"},{"Void Stabs","63442241454221647754878"},{"Rust Choir","42163321621667354656899"},{"Panic Protocol","76598969687332567433457"},
 {"Deep Wound","65353453312554246534567"},{"Wire Teeth","88672775436723776322346"},{"Ghost Packets","33385527353134645765989"},{"Hemo Funk","55244675343111547432235"},
 {"Shatter Cult","79486898765644567544678"},{"Black Hole Talk","54763433831456335766899"},{"Needle Rain","46456917274212858653567"},{"Grave Engine","92834465245563338423356"},
 {"Psycho Scanner","66455764954345667544678"},{"Cursed Bytes","58575887469533567433456"},{"Abattoir Sky","73563342632766455767999"},{"Total Meltdown","99999988877655558655678"}};

struct Svf{float a=0,b=0,lp=0,bp=0;
 void run(float in,float g,float k){float a1=1/(1+g*(g+k)),v3=in-b,v1=a1*a+g*a1*v3,v2=b+g*v1;a=2*v1-a;b=2*v2-b;lp=v2;bp=v1;}};

struct Engine{
 float sr=44100,p[NP]={},note=48,vel=1,amp=0,ph=0,m1=0,m2=0,fb=0,dr[3]={},level=0,hold=0,dcx=0,dcy=0,scope[256]={};
 double beats=0; long long step=-1; uint32_t ns=1; int hc=0,sc=0,sp=0; bool gateOn=false;
 float e[10]={}; // random values for this step
 Svf flt,tex,side;
 std::vector<float> st,comb,dl[2],cm[8],ap[4]; int sw=0,bw=0,dw=0,cw[8]={},aw[4]={},stStart=0,stLen=1,stPos=0; float damp[8]={};
 void prepare(double s){ sr=(float)s; st.assign((size_t)(sr*3),0.f); comb.assign((size_t)(sr*.05f),0.f); for(auto& d:dl) d.assign((size_t)(sr*3),0.f);
  const float t[8]={.0297f,.0371f,.0411f,.0437f,.0533f,.0617f,.0689f,.0773f}; for(int i=0;i<8;++i){cm[i].assign((size_t)(sr*t[i]),0.f);cw[i]=0;damp[i]=0;}
  const float u[4]={.0051f,.0067f,.0126f,.0093f}; for(int i=0;i<4;++i){ap[i].assign((size_t)(sr*u[i]),0.f);aw[i]=0;}
  sw=bw=dw=0;step=-1;amp=0;gateOn=false;flt=tex=side={};fb=hold=dcx=dcy=0; }
 void noteOn(int n,float v){ if(!gateOn){beats=0;step=-1;} note=(float)n;vel=.5f+.5f*v;gateOn=true; }
 void noteOff(){gateOn=false;}
 static float rnd(int a,int b){uint32_t x=(uint32_t)a*374761393u+(uint32_t)b*668265263u;x=(x^(x>>13))*1274126177u;return ((x^(x>>16))&0xffffff)/16777216.f;}
 float noise(){ns^=ns<<13;ns^=ns>>17;ns^=ns<<5;return (ns&0xffffff)/8388608.f-1;}
 static float wrap(float x){return x-std::floor(x);}
 float g(float f){return std::tan(3.14159265f*std::min(std::max(f,30.f),sr*.42f)/sr);}

 void render(float* L,float* R,int n,float bpm){
  static const int spb[6]={2,4,6,8,12,16};
  static const float ratios[10]={.5f,1,1.41f,2,2.76f,3,4.19f,5,7.13f,11.3f};
  static const float semi[8]={0,1,3,6,7,12,13,-12};
  static const float dt[6]={.25f,.333f,.5f,.75f,1,1.5f};
  const int rate=spb[(int)std::lround(p[4]*5)], seed=(int)std::lround(p[7]*9)*131+11;
  const double inc=bpm/60.0/sr; const float spl=sr*60/bpm/rate;
  const int stN=(int)st.size(), dlN=(int)dl[0].size();
  const int dlen=std::min(dlN-1,std::max(1,(int)(sr*60/bpm*dt[(int)std::lround(p[18]*5)])));
  for(int i=0;i<n;++i){
   const long long s=(long long)std::floor(beats*rate+1e-6); const float pos=(float)(beats*rate-s);
   if(s!=step){ step=s; const int k=(int)(s%16);
    for(int j=0;j<10;++j) e[j]=rnd(seed+j,rnd(seed+90+j,(int)s)<p[3]?(int)s+100:k);
    stPos=0; stLen=std::max(32,(int)(spl/(2<<(int)(e[1]*3.99f)))); stStart=(sw-stLen+stN)%stN; }
   const bool stut=e[0]<p[6]*.75f;
   const float open=.12f+p[5]*.88f;
   const bool on=gateOn && pos<open && !(e[2]<p[3]*.18f);
   amp+=((on?1.f:0.f)-amp)*(1-std::exp(-1/(.0012f*sr)));
   const int range=(int)std::lround(p[9]*7);
   const float nt=note+semi[(int)(e[3]*(range+.99f))];
   const float sweep=(e[4]<.5f?1.f:-1.f)*(e[5]<p[8]?pos*36*p[8]:0);
   const float f=std::min(440*std::pow(2.f,(nt+sweep-69)/12),sr*.12f);
   const float ra=ratios[std::min(9,std::max(0,(int)std::lround(p[1]*9+(e[6]-.5f)*p[3]*6)))];
   const float idx=p[0]*p[0]*8*(1+(e[7]-.5f)*p[3]*1.8f)*(1-pos*.6f);
   float x=0;
   for(int o=0;o<2;++o){ // 2x oversampled FM
    m2=wrap(m2+f*ra*1.997f/(sr*2)); const float b=std::sin(6.2831853f*m2+p[2]*2.6f*fb);
    fb=(fb+b)*.5f; m1=wrap(m1+f*ra/(sr*2));
    const float a=std::sin(6.2831853f*m1+idx*.6f*b); ph=wrap(ph+f/(sr*2));
    x+=.5f*std::sin(6.2831853f*ph+idx*a); }
   tex.run(noise(),g(600*std::pow(2.f,e[8]*4.5f+pos*(e[4]<.5f?2:-1))),.08f);
   x+=tex.bp*p[12]*.5f*(e[9]<.7f?1.f:.2f);
   const int hn=1+(int)(p[10]*p[10]*40*(.3f+e[9]));
   if(++hc>=hn){hc=0;const float q=std::pow(2.f,10-p[10]*7);hold=std::round(x*q)/q;}
   if(p[10]>.01f) x=hold;
   flt.run(x,g(120*std::pow(2.f,p[14]*7+(e[8]-.5f)*p[3]*3+(1-pos)*p[15]*2)),1.8f-p[15]*1.7f);
   x=flt.lp*(1-p[15]*.35f)*amp;
   const int cl=(int)comb.size(), cd=std::min(cl-1,(int)(sr*(.0008f+e[6]*.008f)));
   const float cv=comb[(bw-cd+cl)%cl]; comb[bw]=x+cv*p[11]*.9f; bw=(bw+1)%cl; x+=cv*p[11]*.6f;
   st[sw]=x;
   if(stut){ const int q=stPos%stLen; const float fade=std::min(1.f,std::min(q,stLen-q)/64.f);
    x=st[(stStart+q)%stN]*fade; ++stPos; }
   sw=(sw+1)%stN;
   float d=0; const float bf=440*std::pow(2.f,(note-12-69)/12);
   for(int j=0;j<3;++j){ const float det=j==0?1:(j==1?1.007f:1.498f); dr[j]=wrap(dr[j]+bf*det/sr); d+=std::sin(6.2831853f*dr[j]+std::sin(6.2831853f*dr[(j+1)%3])*p[0]*2); }
   side.run(d,g(200+900*(.5f+.5f*(float)std::sin(beats*.7))),.5f);
   amp=std::max(amp,0.f);
   float y=(x+side.bp*p[13]*.12f*(gateOn?1.f:0.f))*vel;
   const float dg=1+p[16]*8; y=std::tanh(y*dg)/std::tanh(dg)*.65f;
   const float hy=y-dcx+.995f*dcy; dcx=y;dcy=hy;y=hy;
   const int rd=(dw-dlen+dlN)%dlN; const float e0=dl[0][rd],e1=dl[1][rd], fbk=p[19]*.82f;
   dl[0][dw]=y*p[17]+e1*fbk; dl[1][dw]=e0*fbk; dw=(dw+1)%dlN;
   const float in=(y+(e0+e1)*.3f)*.18f; float rv[2]={0,0};
   for(int c=0;c<8;++c){ const float o=cm[c][cw[c]]; damp[c]=o*.7f+damp[c]*.3f;
    cm[c][cw[c]]=in+damp[c]*(.7f+p[21]*.27f); cw[c]=(cw[c]+1)%(int)cm[c].size(); rv[c&1]+=o; }
   for(int c=0;c<4;++c){ float& v=rv[c&1]; const float o=ap[c][aw[c]], w=v+o*.5f; ap[c][aw[c]]=w; aw[c]=(aw[c]+1)%(int)ap[c].size(); v=o-w*.5f; }
   float l=y+e0+rv[0]*p[20], r=y+e1+rv[1]*p[20];
   const float mid=(l+r)*.5f, sd=(l-r)*.5f*p[22]*2; const float out=p[23]*p[23]*1.7f;
   L[i]=std::tanh((mid+sd)*out); R[i]=std::tanh((mid-sd)*out);
   level=std::max(std::fabs(y),level*.999f);
   if(++sc>=24){sc=0;scope[sp]=y;sp=(sp+1)&255;}
   beats+=inc;
  }
 }
};
}
