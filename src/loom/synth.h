// Loom | standalone stereo player. One translation unit, C11 and libm.
// Call loom_init on a zeroed LoomPlayer. One loom_frame per sample.
#ifndef LOOM_SYNTH_H
#define LOOM_SYNTH_H
#include <math.h>
#include <stdint.h>
#include <string.h>
#define LOOM_RATE 44100
enum { PAD, BASS, LEAD, KICK, KIT, AIR, ROWS, COLS=8, TILES=6 };
typedef struct {
    int bpm, bars, key, veil, space, warmth;
    unsigned char tile[ROWS][COLS], volume[ROWS], mute[ROWS];
} LoomSong;

typedef struct {
    double phase;
    float hz, level, target, tone;
} Osc;
typedef struct {
    Osc osc[5];
    int frame, step;
    uint32_t random;
    float kickAge, snareAge, hatAge, kickGain, pitch, hatGain;
    float low, band, drum1, drum2, hiss, slow, air, wet[4], line[4][4800];
    int read[4];
} LoomPlayer;

static float unit(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static float sine01(double p) {
    // Smooth polynomial approximation to a sine, phase in cycles.
    float x=(float)p;
    if(x>0.5f) x-=1;
    x *= 4;
    x *= 2 - fabsf(x);
    return x * (0.775f + 0.225f*fabsf(x));
}
static float noise(LoomPlayer *v) {
    v->random=v->random*1664525u+1013904223u;
    return (int32_t)v->random * (1.0f/2147483648.0f);
}
static int loom_length(const LoomSong *s) {
    return (int)((double)LOOM_RATE*240*COLS*s->bars/s->bpm+0.5);
}
static void loom_init(LoomPlayer *v,int frame) {
    memset(v,0,sizeof(*v));
    v->random=71201;
    v->step=-1;
    v->frame=frame;
    v->kickAge=v->snareAge=v->hatAge=10;
}
static float noteHz(int midi) { return 440*exp2f((midi-69)/12.0f); }
static int chordNote(int key,int chord,int degree) {
    static const int scale[]={0,2,3,5,7,8,10};
    static const int root[]={0,5,2,6,3,4};
    int n=root[chord]+degree;
    return 48+key+scale[n%7]+12*(n/7);
}
static void tone(Osc *o,int midi,float level) {
    o->hz=noteHz(midi);
    o->target=level;
}
static const unsigned short kicks[]={0,0x0101,0x1111,0x0481,0x1141,0x4949};
static const unsigned short hats[]={0,0x0404,0x4444,0x4424,0x5454,0x5555};
static const unsigned short bassRhythm[]={0,1,0x0101,0x4444,0x1081,0x5555};
static const int melody[6][4]={
    {0,0,0,0},{4,4,2,2},{2,4,2,0},{0,2,4,2},{4,2,0,2},{0,4,7,4}
};
static void sequence(LoomPlayer *v,const LoomSong *s,int step) {
    int span=16*s->bars, c=step/span, k=step%16, bit=1<<k;
    int harmony=s->tile[PAD][c], bass=s->tile[BASS][c], lead=s->tile[LEAD][c];
    int kick=s->tile[KICK][c], kit=s->tile[KIT][c], j;
    int root=chordNote(s->key,harmony,0);
    int fresh=v->step<0;
    for(j=0;j<3;j++) {
        int n=chordNote(s->key,harmony,2*j);
        if(n>64) n-=12;
        tone(&v->osc[j],n,0.102f/(1+j*0.46f));
    }
    if (!bass) v->osc[3].target=0;
    else if ((bit&bassRhythm[bass]) || fresh) {
        int n=root-24;
        if(n<26) n+=12;
        if(bass==4 && k==7) n+=7;
        if(bass==5 && k%4==2) n+=12;
        tone(&v->osc[3],n,0.23f);
        v->osc[3].tone=1;
    }
    if(!lead) v->osc[4].target=0;
    else {
        int stride=lead==1 ? 32 : lead==2 ? 16 : lead==5 ? 2 : 8;
        int idx=((step%span)/stride)%4;
        if(fresh || !(step%stride) || !(step%span)) {
            int n=chordNote(s->key,harmony,melody[lead][idx]);
            while(n>74) n-=12;
            if(n<55) n+=12;
            tone(&v->osc[4],n,0.119f);
            v->osc[4].tone=1;
        }
    }
    if(kicks[kick]&bit) {
        v->kickAge=0;
        v->kickGain=k==0 ? 0.61f : 0.49f;
        v->pitch=0;
    }
    if(hats[kit]&bit) {
        v->hatAge=0;
        v->hatGain=0.16f+0.022f*noise(v);
    }
    if((kit>=2 && k==12) || (kit>=3 && k==4)) v->snareAge=0;
    v->step=step;
}
static void loom_frame(LoomPlayer *v,const LoomSong *s,float *out) {
    const float dt=1.0f/LOOM_RATE;
    int step=(int)((double)v->frame*s->bpm/(LOOM_RATE*15));
    float t=v->frame*dt, mix[2]={0,0}, gain[ROWS], sum=0;
    int i, col, bass, lead;
    if(step>=s->bars*16*COLS) step=s->bars*16*COLS-1;
    if(step!=v->step) sequence(v,s,step);
    col=step/(s->bars*16);
    bass=s->tile[BASS][col]; lead=s->tile[LEAD][col];
    for(i=0;i<ROWS;i++) gain[i]=s->mute[i] ? 0 : s->volume[i]*0.01f;
    // A held chord, a pulsed sub and a single recurring melodic contour.
    for(i=0;i<5;i++) {
        Osc *o=&v->osc[i];
        float pan=i==0 ? 0 : i==1 ? -0.54f : i==2 ? 0.54f : i==3 ? 0 : 0.16f;
        float attack=i<3 ? 0.00009f : i==3 ? 0.003f : lead==5 ? 0.002f : 0.00021f;
        float amp,x;
        o->level+=(o->target-o->level)*attack;
        if(!o->target && o->level<1e-8f) o->level=0;
        if(!o->tone || o->tone<1e-7f) o->tone=0;
        else o->tone*=i==3 ? 0.99984f : 0.99989f;
        o->phase+=o->hz*dt;
        if(o->phase>=1) o->phase-=1;
        x=sine01(o->phase);
        amp=o->level*gain[i<3?PAD:i-2];
        if(i==3 && bass>=2) amp*=0.18f+0.82f*o->tone;
        if(i==4 && lead>=3) amp*=0.33f+0.67f*o->tone;
        if(i<3) amp*=0.85f+0.15f*sinf(t*(0.62f+i*0.17f)+i);
        x+=x*(3-4*x*x)*(0.02f+0.0014f*s->warmth);
        mix[0]+=amp*x*(1-pan);
        mix[1]+=amp*x*(1+pan);
    }
    {
        float a=v->kickAge, sweep=1/(1+95*a);
        float env=unit(1-a*1.95f), sn=unit(1-v->snareAge*4), hat=unit(1-v->hatAge*8);
        float click=noise(v), air=noise(v);
        float open=1-s->veil*0.01f, wall=0.027f+open*(0.26f+0.13f*sinf(0.82f*t));
        float drum, wind;
        v->pitch+=(48+130*sweep*sweep)*dt;
        if(v->pitch>=1) v->pitch-=1;
        drum=gain[KICK]*v->kickGain*env*env*unit(a*170)*sine01(v->pitch);
        drum+=gain[KIT]*(sn*sn*(click*0.28f+0.095f*sinf(v->snareAge*1160))
                       +hat*hat*v->hatGain*(click-v->hiss*0.65f));
        v->hiss=click;
        v->kickAge+=dt; v->snareAge+=dt; v->hatAge+=dt;
        if(fabsf(v->drum1)<1e-14f) v->drum1=0;
        if(fabsf(v->drum2)<1e-14f) v->drum2=0;
        v->drum1+=wall*(drum-v->drum1);
        v->drum2+=wall*(v->drum1-v->drum2);
        // Intermittent wind outside the filtered drum room.
        v->slow=0.5f+0.5f*sinf(t*0.91f+0.8f*sinf(t*0.47f));
        v->low+=0.041f*v->band;
        v->band+=0.041f*(air-v->low-0.8f*v->band);
        v->air+=0.00012f*(s->tile[AIR][col]-v->air);
        wind=gain[AIR]*v->air*0.041f*v->low*v->slow*v->slow;
        for(i=0;i<2;i++)
            mix[i]=mix[i]*(1-0.22f*env*gain[KICK])+v->drum2+wind*(i?1.32f:0.68f);
    }
    // Diffuse stereo reflections. The feedback matrix preserves energy
    // before applying absorption, so even the longest setting stays stable.
    for(i=0;i<4;i++) {
        v->wet[i]+=0.18f*(v->line[i][v->read[i]]-v->wet[i]);
        sum+=0.5f*v->wet[i];
    }
    for(i=0;i<4;i++) {
        static const int lengths[]={1657,2473,3163,4751};
        v->line[i][v->read[i]]=mix[i&1]*(i<2?0.31f:-0.31f)
                  +(sum-v->wet[i])*(0.52f+0.0039f*s->space);
        if(++v->read[i]==lengths[i]) v->read[i]=0;
    }
    for(i=0;i<2;i++) {
        float x=1.45f*(mix[i]+s->space*0.005f*(v->wet[i]-v->wet[i+2]));
        float fade=unit((loom_length(s)-v->frame)*dt*1.45f)*unit(v->frame*dt*14);
        out[i]=fade*x/sqrtf(1+x*x);
    }
    ++v->frame;
}
#endif
