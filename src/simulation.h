#pragma once
// One workgroup records two float4 values per element at each fixed step.
typedef struct { float pull, bounce; } Force;
static ID3D11Buffer *history,*controls;
static ID3D11ShaderResourceView *bodyView,*forceView;
static ID3D11UnorderedAccessView *historyWrite;
static int ready,bodyStride,bodyCapacity,sampleCapacity;
static Force *cachedForces;
#ifndef STRATA_EDITOR
static float *forces;
#endif

static int initSimulation(int count,float seconds)
{
    D3D11_BUFFER_DESC desc={0};
    D3D11_SHADER_RESOURCE_VIEW_DESC view={0};
    ID3D11Buffer *data=0;
    ID3D11ShaderResourceView *srv=0;
    ID3D11UnorderedAccessView *uav=0;
    if(count<1 || count>MaxBodies) return 0;
    // The solver exposes absolute history indices to user shaders.
    // Allocate only the requested duration, checking byte counts before multiplication.
    int steps=(int)(seconds*SimHz)+3;
    if(steps>0x7fffffff/(int)(sizeof(Four)*2)/count) return 0;
    if(steps>sampleCapacity) {
        ID3D11Buffer *newControls;
        ID3D11ShaderResourceView *newView=0;
        Force *storage;
        newControls=buffer(sizeof(Force)*steps,D3D11_BIND_SHADER_RESOURCE,0);
        view.Format=DXGI_FORMAT_R32G32_FLOAT;
        view.ViewDimension=D3D11_SRV_DIMENSION_BUFFER;
        view.Buffer.NumElements=steps;
        if(!newControls) return 0;
        if(FAILED(ID3D11Device_CreateShaderResourceView(device,(ID3D11Resource*)newControls,&view,&newView))) {
            ID3D11Buffer_Release(newControls);
            return 0;
        }
        storage=(Force*)VirtualAlloc(0,2*sizeof(Force)*steps,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
        if(!storage) {
            ID3D11ShaderResourceView_Release(newView);
            ID3D11Buffer_Release(newControls);
            return 0;
        }
        if(cachedForces) {
            VirtualFree(cachedForces,0,MEM_RELEASE);
            ID3D11ShaderResourceView_Release(forceView);
            ID3D11Buffer_Release(controls);
        }
        cachedForces=storage;
#ifndef STRATA_EDITOR
        forces=(float*)(storage+steps);
#endif
        controls=newControls;forceView=newView;sampleCapacity=steps;
        ready=0;
    }
    if(count*steps<=bodyCapacity) return 1;
    desc.StructureByteStride=sizeof(Four)*2;
    desc.ByteWidth=desc.StructureByteStride*count*steps;
    desc.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_UNORDERED_ACCESS;
    desc.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
    if(FAILED(ID3D11Device_CreateBuffer(device,&desc,0,&data)) ||
       FAILED(ID3D11Device_CreateShaderResourceView(device,(ID3D11Resource*)data,0,&srv)) ||
       FAILED(ID3D11Device_CreateUnorderedAccessView(device,(ID3D11Resource*)data,0,&uav))) {
        if(srv) ID3D11ShaderResourceView_Release(srv);
        if(data) ID3D11Buffer_Release(data);
        return 0;
    }
    if(history) {
        ID3D11UnorderedAccessView_Release(historyWrite);
        ID3D11ShaderResourceView_Release(bodyView);
        ID3D11Buffer_Release(history);
    }
    history=data;bodyView=srv;historyWrite=uav;bodyCapacity=count*steps;ready=0;
    return 1;
}

static void simulate(float t,const float *curve,ID3D11ComputeShader *kernel)
{
    int samples=(int)(frame.timing.x*SimHz)+3;
    if(samples>sampleCapacity) samples=sampleCapacity;
    static ID3D11ComputeShader *previous;
    if(previous!=kernel) {ready=0;previous=kernel;}
    int last=(int)(t*SimHz)+1,dirty=!ready,i;
    if(last>=bodyCapacity/bodyStride) last=bodyCapacity/bodyStride-1;
    if(last>=samples) last=samples-1;
    ID3D11UnorderedAccessView *empty=0;
    for(i=0;i<samples;i++) {
        float a=curve?curve[2*i]:1, b=curve?curve[2*i+1]:1;
        if(cachedForces[i].pull!=a || cachedForces[i].bounce!=b) {
            cachedForces[i].pull=a;cachedForces[i].bounce=b;
            if(ready>=i) ready=i>0?i-1:0;
            dirty=1;
        }
    }
    if(dirty) {
        ID3D11DeviceContext_UpdateSubresource(ctx,(ID3D11Resource*)controls,0,0,cachedForces,0,0);

    }
    if(ready>=last) return;
    ID3D11DeviceContext_CSSetConstantBuffers(ctx,0,1,&constants);
    ID3D11DeviceContext_CSSetShader(ctx,kernel,0,0);
    ID3D11DeviceContext_CSSetShaderResources(ctx,5,1,&forceView);
    ID3D11DeviceContext_CSSetUnorderedAccessViews(ctx,1,1,&historyWrite,0);
    while(ready<last) {
        int batch=bodyStride>128?8:48;
        int end=ready+batch<last?ready+batch:last;
        frame.pass.x=(float)ready;frame.pass.y=(float)end;
        ID3D11DeviceContext_UpdateSubresource(ctx,(ID3D11Resource*)constants,0,0,&frame,0,0);
        ID3D11DeviceContext_Dispatch(ctx,1,1,1);
        ready=end;
    }
    ID3D11DeviceContext_CSSetUnorderedAccessViews(ctx,1,1,&empty,0);
}

