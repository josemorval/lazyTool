#define STRATA_EDITOR
// The offline worker sets these before any D3D resources are allocated.
static int renderWidth,renderHeight;
#define WIDTH renderWidth
#define HEIGHT renderHeight
#include "../demo.c"

// Keep the tiny C player independent of the C++ editor and its UI libraries.
int startRenderer(HWND hwnd, int width, int height, ID3D11Device **dev, ID3D11DeviceContext **context, IDXGISwapChain **chain)
{
    renderWidth=width;renderHeight=height;
    window=hwnd;
    if(!graphics()) return 0;
    ID3D11RenderTargetView_Release(output.rt);
    if(!target(&output,WIDTH,HEIGHT)) return 0;
    *dev=device;
    *context=ctx;
    *chain=swap;
    return initGraph() && initWire();
}

void previewFx(const float *fx,float seconds,int dofQuality) {
    setFx(fx);
    frame.timing.x=seconds;
    frame.quality.x=(float)dofQuality;
}

const char *setGpuShaders(const char *text,UINT size,int validateOnly,int simulation,float seconds)
{
    return graphShaders(text,size,validateOnly,simulation,seconds);
}

ID3D11ShaderResourceView *preview(float t,const float *values,int pass,const float *curve,const GpuOp *ops)
{
    frame.effects=four(vec(values[0],values[1],values[2]),values[3]);
    frame.grading=four(vec(values[4],values[5],values[6]),(float)pass);
    frame.weather=four(vec(values[7],values[8],values[9]),values[10]);
    HRESULT hr=renderGraph(t,ops,curve);
    finishMonitor();
    if(FAILED(hr)) return 0;
    ID3D11DeviceContext_OMSetRenderTargets(ctx,0,0,0);
    return output.srv;
}

// A focus gesture reads just one HDR pixel. Alpha is linear view-space depth.
int pickFocus(float u,float v,float *point) {
    static ID3D11Texture2D *pixel;
    D3D11_BOX region={0,0,0,0,0,1};
    D3D11_MAPPED_SUBRESOURCE mapped;
    ID3D11Resource *src;
    unsigned half;
    float z;
    Vec ray,world;
    if(!(u>=0 && u<1 && v>=0 && v<1 && frame.forward.w>.001f)) return 0;
    if(!pixel) {
        D3D11_TEXTURE2D_DESC desc={0};
        desc.Width=desc.Height=desc.ArraySize=desc.MipLevels=desc.SampleDesc.Count=1;
        desc.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;
        desc.Usage=D3D11_USAGE_STAGING;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        if(FAILED(ID3D11Device_CreateTexture2D(device,&desc,0,&pixel))) return 0;
    }
    region.left=(UINT)(u*WIDTH);region.top=(UINT)(v*HEIGHT);
    region.right=region.left+1;region.bottom=region.top+1;
    ID3D11RenderTargetView_GetResource(scene.rt,&src);
    ID3D11DeviceContext_CopySubresourceRegion(ctx,(ID3D11Resource*)pixel,0,0,0,0,src,0,&region);
    ID3D11Resource_Release(src);
    if(FAILED(ID3D11DeviceContext_Map(ctx,(ID3D11Resource*)pixel,0,D3D11_MAP_READ,0,&mapped))) return 0;
    half=((unsigned short*)mapped.pData)[3];
    ID3D11DeviceContext_Unmap(ctx,(ID3D11Resource*)pixel,0);
    // Ignore near-zero depth, non-finite values and the background marker (60).
    if(half<0x2e66 || half>=0x7c00 || half==0x5380) return 0;
    z=(1+(half&1023)/1024.f)*(1u<<(half>>10))/32768.f;
    ray=vec(frame.forward.x,frame.forward.y,frame.forward.z);
    ray=add(ray,scale(vec(frame.right.x,frame.right.y,frame.right.z),(2*u-1)*frame.right.w/frame.forward.w));
    ray=add(ray,scale(vec(frame.up.x,frame.up.y,frame.up.z),(1-2*v)/frame.forward.w));
    world=add(vec(frame.eye.x,frame.eye.y,frame.eye.z),scale(ray,z));
    point[0]=world.x;point[1]=world.y;point[2]=world.z;
    return 1;
}

// Test-only readback. The interactive renderer keeps the complete trajectory on the GPU.
unsigned stateHash(int step)
{
    D3D11_BUFFER_DESC desc={0};
    D3D11_MAPPED_SUBRESOURCE map;
    ID3D11Buffer *readback;
    D3D11_BOX range={0,0,0,0,1,1};
    unsigned i,h=2166136261u;
    if(!history || step<0 || step>ready) return 0;
    desc.ByteWidth=bodyStride*2*sizeof(Four);
    desc.Usage=D3D11_USAGE_STAGING;
    desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    if(FAILED(ID3D11Device_CreateBuffer(device,&desc,0,&readback))) return 0;
    range.left=step*desc.ByteWidth;
    range.right=range.left+desc.ByteWidth;
    ID3D11DeviceContext_CopySubresourceRegion(ctx,(ID3D11Resource*)readback,0,0,0,0,(ID3D11Resource*)history,0,&range);
    if(SUCCEEDED(ID3D11DeviceContext_Map(ctx,(ID3D11Resource*)readback,0,D3D11_MAP_READ,0,&map))) {
        for(i=0;i<desc.ByteWidth/4;i++) {
            UINT bits=((UINT*)map.pData)[i];
            if((bits&0x7f800000u)==0x7f800000u) {h=0;break;}
        }
        if(h) for(i=0;i<desc.ByteWidth;i++) h=(h^((unsigned char*)map.pData)[i])*16777619u;
        ID3D11DeviceContext_Unmap(ctx,(ID3D11Resource*)readback,0);
    } else h=0;
    ID3D11Buffer_Release(readback);
    return h;
}
