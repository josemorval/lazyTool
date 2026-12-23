#pragma once
#include "gpu_types.h"
// Outgoing interpolation. Harmonic tangents keep a cubic segment inside its endpoints.
enum { HoldKey, LinearKey, SmoothKey, KeyLimit=1024 };
typedef struct {int port,ms,ease;float value;} MotionKey;
typedef struct {int before,left,right,after;} Neighbors;
static inline void locateKey(Neighbors* n,int i,int ms,float time,const int* times) {
    if(ms<=time) {
        if(n->left<0 || ms>times[n->left]) {n->before=n->left;n->left=i;}
        else if(n->before<0 || ms>times[n->before]) n->before=i;
    } else {
        if(n->right<0 || ms<times[n->right]) {n->after=n->right;n->right=i;}
        else if(n->after<0 || ms<times[n->after]) n->after=i;
    }
}
static inline float tangent(float a,float b) {return a*b>0?2*a*b/(a+b):0;}
static inline float segment(float ms,const int* times,Neighbors n,int mode,float p,float a,float b,float q) {
    float dt=(float)(times[n.right]-times[n.left]),u=(ms-times[n.left])/dt;
    float m=0,k=0;
    if(mode==HoldKey) return a;
    if(mode==LinearKey) return a+(b-a)*u;
    if(n.before>=0) m=tangent((a-p)*dt/(times[n.left]-times[n.before]),b-a);
    if(n.after>=0) k=tangent((q-b)*dt/(times[n.after]-times[n.right]),b-a);
    return a+(b-a)*u*u*(3-2*u)+u*(1-u)*((1-u)*m-u*k);
}
static inline float sampleTrack(const MotionKey* keys,int count,int port,float ms,float fallback) {
    int i; static int times[KeyLimit];
    Neighbors n={-1,-1,-1,-1};
    for(i=0;i<count;i++) if(keys[i].port==port) {
        times[i]=keys[i].ms;locateKey(&n,i,times[i],ms,times);
    }
    if(n.left<0) return n.right<0?fallback:keys[n.right].value;
    if(n.right<0) return keys[n.left].value;
    if(n.before>=0 && keys[n.before].ease!=SmoothKey) n.before=-1;
    if(keys[n.right].ease!=SmoothKey) n.after=-1;
    return segment(ms,times,n,keys[n.left].ease,n.before<0?0:keys[n.before].value,
        keys[n.left].value,keys[n.right].value,n.after<0?0:keys[n.after].value);
}
static inline int cameraAt(const GpuOp* ops,float ms,GpuOp* pose) {
    int i,times[GShots];
    Neighbors n={-1,-1,-1,-1};
    ops+=GGrid;
    for(i=0;i<GShots;i++) if(ops[i].kind==Camera) {
        times[i]=ops[i].count;locateKey(&n,i,times[i],ms,times);
    }
    if(n.left<0) return -1;
    *pose=ops[n.left];
    if(n.right>=0 && pose->ease!=HoldKey) {
        if(n.before>=0 && ops[n.before].ease!=SmoothKey) n.before=-1;
        if(ops[n.right].ease!=SmoothKey) n.after=-1;
        for(i=0;i<8;i++) {
            int j=i%4;
            float* dst=i<4?pose->arg:pose->aim;
            #define COMPONENT(s) (i<4?ops[s].arg[j]:ops[s].aim[j])
            dst[j]=segment(ms,times,n,pose->ease,n.before<0?0:COMPONENT(n.before),
                dst[j],COMPONENT(n.right),n.after<0?0:COMPONENT(n.after));
            #undef COMPONENT
        }
    }
    return GGrid+n.left;
}
