// Compact playback of the scalar grid. Keep operator semantics in sync with editor/project.h.
static void evaluateGraph(float t,float *result)
{
    float channels[3]={1,1,1},signal[3]={0,0,0};
    int i;
    for(i=0;i<11;i++) result[i]=1;
    for(i=0;clips[i].event>=0;i++) {
        int e=clips[i].event;
        float u=(t-clips[i].start)/clips[i].length;
        if(u>=0 && u<1) {
            float f=e==1?sine(u*3.14159265f):(e==0?u:1-u);
            signal[e]=maxf(signal[e],f*f*(3-2*f));
        }
    }
    for(i=0;graph[i].kind;i++) {
        float *value=&channels[column[i]];
        int port=graph[i].port;
        float a=graph[i].amount;
        switch(graph[i].kind) {
        case 1: *value=a;break;
        case 2: *value*=a;break;
        case 3: *value+=a*sine(t*graph[i].rate*6.2831853f);break;
        case 4: *value+=a*signal[port];break;
        case 5: result[port]=clamp(*value,port==5||port==6?.15f:0,8); *value=1;break;
        case 6: *value=1;break;
        }
    }
#if KEY_COUNT
    for(i=0;i<11;i++) result[i]=sampleTrack(motionKeys,KEY_COUNT,i,t*1000,result[i]);
#endif
}
static void applyProject(float time)
{
    float value[11];
#ifdef GPU_SIMULATION
    static int baked;
    if(!baked) {
        int i;
        for(i=0;i<sampleCapacity;i++) {
            evaluateGraph((float)i/SimHz,value);
            forces[2*i]=value[7];forces[2*i+1]=value[8];
        }
        baked=1;
    }
#endif
    setFx(projectFx);
    frame.quality.x=DOF_QUALITY;
    evaluateGraph(time,value);
    frame.effects=four(vec(value[0],value[1],value[2]),value[3]);
    frame.grading=four(vec(value[4],value[5],value[6]),0);
    frame.weather=four(vec(value[7],value[8],value[9]),value[10]);

}
