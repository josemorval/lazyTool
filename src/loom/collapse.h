// Weighted tile collapse on a 6 x 8 arrangement. Each bit is one allowed pattern.
#include "synth.h"
typedef struct {
    LoomSong music;
    unsigned char lock[ROWS][COLS],energy[COLS];
    int density, variation, style;
    uint32_t seed;
} Project;
typedef struct { unsigned char bits[ROWS][COLS]; } Wave;
static unsigned randomStep(uint32_t *r) {
    *r^=*r<<13; *r^=*r>>17; *r^=*r<<5;
    return *r;
}
static int compatible(int row,int a,int b,int vertical) {
    if(vertical) {
        // The chord defines all pitched notes. Avoid competing fast patterns.
        if(row==BASS) return a<4 || b!=5;
        if(row==KICK) return a || b<=1;
        if(row==KIT) return a<4 || b<4;
        return 1;
    }
    if(row==PAD) {
        // i, VI, III, VII, iv and v in a natural minor scale.
        static const int next[]={63,29,43,55,43,19};
        return (next[a]>>b)&1;
    }
    if(row==AIR) return abs(a-b)<=3;
    if(!a || !b) return a+b!=5;
    return abs(a-b)<=3;
}
static int propagate(Wave *w) {
    int change,r,c,d,a,b;
    do {
        change=0;
        for(r=0;r<ROWS;r++) for(c=0;c<COLS;c++) for(d=0;d<2;d++) {
            int y=r+d,x=c+1-d,keep=0,other=0;
            if(y>=ROWS || x>=COLS) continue;
            for(a=0;a<TILES;a++) if(w->bits[r][c]&(1<<a))
                for(b=0;b<TILES;b++) if((w->bits[y][x]&(1<<b)) && compatible(r,a,b,d)) {
                    keep|=1<<a; other|=1<<b;
                }
            if(!keep) return 0;
            if(keep!=w->bits[r][c] || other!=w->bits[y][x]) change=1;
            w->bits[r][c]=(unsigned char)keep;
            w->bits[y][x]=(unsigned char)other;
        }
    } while(change);
    return 1;
}
static float weight(const Project *p,const Wave *w,int r,int c,int k) {
    int energy=p->energy[c]+p->density-50;
    int target=energy/20;
    float value;
    if(r==PAD) {
        value=(c==0 || c==7) ? (k==0 ? 32.0f : 1.0f) : (k<=3 ? 5.0f : 2.0f);
    } else {
        if(r==AIR) target=energy<45 ? 2 : 1;
        if(r==BASS) target++;
        if(r==KIT) target--;
        if(r==LEAD && p->style==0 && target>2) target=2;
        if(r==KICK && p->style==0 && target>=2) target=2;
        if(p->style==1 && r==LEAD && energy>55) target=5;
        if(p->style==2 && (r==KICK || r==KIT)) target-=2;
        if(target<0) target=0;
        if(target>5) target=5;
        value=18.0f/(1+5*abs(k-target)*abs(k-target));
        if((r==KICK || r==KIT) && (c==7 || energy<20)) value*=k==0 ? 12 : 0.1f;
        if(r==LEAD && k==0 && energy>=25) value*=0.2f;
    }
    // Return to a motif after two sections; variation loosens that preference.
    if(c>=2 && w->bits[r][c-2]==(1<<k)) value*=1+(100-p->variation)*0.041f;
    if(c>0 && w->bits[r][c-1]==(1<<k)) value*=r==PAD ? 0.19f : 1.7f-p->variation*0.013f;
    return value;
}
static int collapse(const Project *p,Wave *w,uint32_t *rng,int *budget) {
    int r,c,k,y=-1,x=0,choices;
    float best=100;
    if(--*budget<0 || !propagate(w)) return 0;
    for(r=0;r<ROWS;r++) for(c=0;c<COLS;c++) {
        int bits=w->bits[r][c];
        float sum=0,logs=0,h;
        if(!(bits&(bits-1))) continue;
        for(k=0;k<TILES;k++) if(bits&(1<<k)) {
            float a=weight(p,w,r,c,k);
            sum+=a; logs+=a*logf(a);
        }
        h=logf(sum)-logs/sum+(randomStep(rng)%100)*0.000001f;
        if(h<best) { best=h; y=r; x=c; }
    }
    if(y<0) return 1;
    choices=w->bits[y][x];
    while(choices && *budget>0) {
        Wave candidate=*w;
        float sum=0,pick;
        int tile=0;
        for(k=0;k<TILES;k++) if(choices&(1<<k)) sum+=weight(p,w,y,x,k);
        pick=sum*(randomStep(rng)%100000)*0.00001f;
        for(k=0;k<TILES;k++) if(choices&(1<<k)) {
            tile=k;
            pick-=weight(p,w,y,x,k);
            if(pick<=0) break;
        }
        candidate.bits[y][x]=(unsigned char)(1<<tile);
        if(collapse(p,&candidate,rng,budget)) { *w=candidate; return 1; }
        choices&=~(1<<tile);
    }
    return 0;
}
// A negative row regenerates the whole piece. A negative column regenerates a track.
static int generate(Project *p,int row,int col) {
    int r,c,k,budget=512;
    uint32_t rng=p->seed;
    Wave w;
    for(r=0;r<ROWS;r++) for(c=0;c<COLS;c++) {
        int keep=p->lock[r][c] || (row>=0 && r!=row) || (col>=0 && c!=col);
        if(r==PAD && (p->lock[LEAD][c] || p->lock[BASS][c])) keep=1;
        w.bits[r][c]=(unsigned char)(keep ? 1<<p->music.tile[r][c] : 63);
        if(!keep && row==r && col==c) w.bits[r][c]&=~(1<<p->music.tile[r][c]);
    }
    if(!collapse(p,&w,&rng,&budget)) return 0;
    for(r=0;r<ROWS;r++) for(c=0;c<COLS;c++)
        for(k=0;k<TILES;k++) if(w.bits[r][c]==(1<<k)) p->music.tile[r][c]=(unsigned char)k;
    return 1;
}
static Project initial(int style) {
    static const unsigned char curves[3][8]={{15,37,53,68,43,75,86,16},{33,57,79,84,38,77,97,30},{10,22,32,55,22,57,62,12}};
    Project p={0};
    int i;
    p.music.bpm=style==1?116:style==2?72:90;
    p.music.bars=4; p.music.key=2; p.music.veil=style==1?39:83;
    p.music.space=style==2?86:64; p.music.warmth=35;
    p.style=style; p.seed=1847; p.density=50; p.variation=43;
    memcpy(p.energy,curves[style],COLS);
    for(i=0;i<ROWS;i++) p.music.volume[i]=(unsigned char)(i==AIR?39:85);
    generate(&p,-1,-1);
    return p;
}

// Return a bit mask of neighbours that need a different tile.
static int conflicts(const Project *p,int r,int c,int k) {
    const unsigned char (*t)[COLS]=p->music.tile;
    int mask=0;
    if(c && !compatible(r,t[r][c-1],k,0)) mask|=1;
    if(c+1<COLS && !compatible(r,k,t[r][c+1],0)) mask|=2;
    if(r && !compatible(r-1,t[r-1][c],k,1)) mask|=4;
    if(r+1<ROWS && !compatible(r,k,t[r+1][c],1)) mask|=8;
    return mask;
}
static int insertTile(Project *p,int r,int c,int k) {
    Project trial=*p;
    int mask=conflicts(p,r,c,k),i,j;
    if(p->lock[r][c] || (r==PAD && (p->lock[LEAD][c] || p->lock[BASS][c]))) return 0;
    trial.music.tile[r][c]=(unsigned char)k;
    if(mask) {
        memset(trial.lock,1,sizeof trial.lock);
        for(i=0;i<ROWS;i++) for(j=0;j<COLS;j++) {
            if(p->lock[i][j]) continue;
            if(i==r && ((j==c-1 && (mask&1)) || (j==c+1 && (mask&2))))
                trial.lock[i][j]=0;
            if(j==c && ((i==r-1 && (mask&4)) || (i==r+1 && (mask&8))))
                trial.lock[i][j]=0;
        }
        // Artificial locks should not freeze a chord that can be adjusted.
        if(r==PAD) {
            Wave w;
            uint32_t rng=p->seed;
            int budget=128;
            for(i=0;i<ROWS;i++) for(j=0;j<COLS;j++)
                w.bits[i][j]=(unsigned char)(trial.lock[i][j] || p->lock[LEAD][j] || p->lock[BASS][j]
                             ? 1<<trial.music.tile[i][j] : 63);
            if(!collapse(&trial,&w,&rng,&budget)) return 0;
            for(j=0;j<COLS;j++) for(i=0;i<TILES;i++)
                if(w.bits[PAD][j]==(1<<i)) trial.music.tile[PAD][j]=(unsigned char)i;
        } else if(!generate(&trial,-1,-1)) return 0;
    }
    p->music=trial.music;
    return mask ? 2 : 1;
}
