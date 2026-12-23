#pragma once
#include "motion.h"
#include "simulation.h"

typedef struct {
    int capacity;
    ID3D11Buffer *buffer;
    ID3D11ShaderResourceView *srv;
    ID3D11UnorderedAccessView *uav;
} ItemBuffer;
static ItemBuffer streams[GCols][2];
static Target canvases[GImages+1];
#define generatedImage canvases[GImages]
static int canvasWidth[GImages+1],canvasHeight[GImages+1],storedCount[GResources];
static ItemBuffer savedItems[GResources],persistent[GResources],compacted;
static float lastTick[GResources],displayTime;
static ID3D11Buffer *indirectArgs;
static ID3D11UnorderedAccessView *indirectUav;
static void resetHistory(void) {
    int i;for(i=0;i<GResources;i++) lastTick[i]=-1;
}
static void publish(int slot,ID3D11ShaderResourceView *srv) {
    ID3D11DeviceContext_CSSetShaderResources(ctx,slot,1,&srv);
    ID3D11DeviceContext_VSSetShaderResources(ctx,slot,1,&srv);
    ID3D11DeviceContext_PSSetShaderResources(ctx,slot,1,&srv);
}
static void releaseCanvas(int n) {
    Target *rt=canvases+n;
    if(rt->srv) {ID3D11ShaderResourceView_Release(rt->srv);rt->srv=0;}
    if(rt->rt) {ID3D11RenderTargetView_Release(rt->rt);rt->rt=0;}
    canvasWidth[n]=canvasHeight[n]=0;
}
static int ensureCanvas(int n,int w,int h) {
    if(canvasWidth[n]==w && canvasHeight[n]==h) return 1;
    releaseCanvas(n);
    if(!target(&canvases[n],w,h)) return 0;
    canvasWidth[n]=w;canvasHeight[n]=h;
    return 1;
}
static void releaseStream(ItemBuffer *s) {
    if(s->srv) ID3D11ShaderResourceView_Release(s->srv);
    if(s->uav) ID3D11UnorderedAccessView_Release(s->uav);
    if(s->buffer) ID3D11Buffer_Release(s->buffer);
}
static int ensureStream(ItemBuffer *s,int count) {
    D3D11_BUFFER_DESC desc={0};
    ItemBuffer tmp={0};
    if(s->capacity>=count) return 1;
    tmp.capacity=count;
    desc.StructureByteStride=32;
    desc.ByteWidth=count*32;
    desc.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_UNORDERED_ACCESS;
    desc.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
    if(FAILED(ID3D11Device_CreateBuffer(device,&desc,0,&tmp.buffer)) ||
       FAILED(ID3D11Device_CreateShaderResourceView(device,(ID3D11Resource*)tmp.buffer,0,&tmp.srv)) ||
       FAILED(ID3D11Device_CreateUnorderedAccessView(device,(ID3D11Resource*)tmp.buffer,0,&tmp.uav))) {
        releaseStream(&tmp);return 0;
    }
    releaseStream(s);
    *s=tmp;
    return 1;
}
static int ensureIndirect(void) {
    D3D11_BUFFER_DESC desc={0};
    D3D11_UNORDERED_ACCESS_VIEW_DESC view={0};
    if(indirectUav) return 1;
    desc.ByteWidth=20;
    desc.BindFlags=D3D11_BIND_UNORDERED_ACCESS;
    desc.MiscFlags=D3D11_RESOURCE_MISC_DRAWINDIRECT_ARGS|D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS;
    view.Format=DXGI_FORMAT_R32_TYPELESS;
    view.ViewDimension=D3D11_UAV_DIMENSION_BUFFER;
    view.Buffer.NumElements=5;
    view.Buffer.Flags=D3D11_BUFFER_UAV_FLAG_RAW;
    return SUCCEEDED(ID3D11Device_CreateBuffer(device,&desc,0,&indirectArgs)) &&
        SUCCEEDED(ID3D11Device_CreateUnorderedAccessView(device,(ID3D11Resource*)indirectArgs,&view,&indirectUav));
}
static ID3D11Buffer *argsBuffer,*indices[GCols];
static int resolution[GCols];
static ID3D11ComputeShader *generator,*simKernel;
static ID3D11VertexShader *surface;
static ID3D11PixelShader *shade,*layer;
static ID3DBlob *diagnostic;
static ID3D11BlendState *screenAdd,*additive,*materialBlend[BlendCount];
#if !defined(STRATA_EDITOR) && !PLAYER_KEYS
static ID3D11DepthStencilState *readDepth;
#endif

static int initGraph(void)
{
    int i;
    for(i=0;i<GCols;i++) {
        indices[i]=buffer(64*64*6*sizeof(unsigned short),D3D11_BIND_INDEX_BUFFER,0);
        if(!indices[i]) return 0;
    }
    {
        static D3D11_BLEND_DESC blend;
        static D3D11_DEPTH_STENCIL_DESC depthDesc;
        D3D11_RENDER_TARGET_BLEND_DESC *rt=&blend.RenderTarget[0];
        rt->BlendEnable=TRUE;
        rt->SrcBlend=rt->DestBlend=rt->SrcBlendAlpha=rt->DestBlendAlpha=D3D11_BLEND_ONE;
        rt->BlendOp=D3D11_BLEND_OP_ADD;
        rt->BlendOpAlpha=D3D11_BLEND_OP_MIN;
        rt->RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_ALL;
        depthDesc.DepthEnable=TRUE;
        depthDesc.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ZERO;
        depthDesc.DepthFunc=D3D11_COMPARISON_LESS_EQUAL;
        if(FAILED(ID3D11Device_CreateBlendState(device,&blend,&additive)) ||
           FAILED(ID3D11Device_CreateDepthStencilState(device,&depthDesc,&readDepth))) return 0;
        rt->BlendOpAlpha=D3D11_BLEND_OP_ADD;
        if(FAILED(ID3D11Device_CreateBlendState(device,&blend,&screenAdd))) return 0;
        // The scene alpha channel must remain the depth of the nearest solid.
        rt->RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_RED|D3D11_COLOR_WRITE_ENABLE_GREEN|D3D11_COLOR_WRITE_ENABLE_BLUE;
        rt->BlendOpAlpha=D3D11_BLEND_OP_ADD;
        for(i=BlendAdd;i<BlendCount;i++) {
            rt->SrcBlend=i==BlendPremul?D3D11_BLEND_ONE:D3D11_BLEND_SRC_ALPHA;
            rt->DestBlend=i==BlendAdd?D3D11_BLEND_ONE:D3D11_BLEND_INV_SRC_ALPHA;
            if(FAILED(ID3D11Device_CreateBlendState(device,&blend,&materialBlend[i]))) return 0;
        }
    }
    argsBuffer=buffer(GSize*sizeof(Four),D3D11_BIND_CONSTANT_BUFFER,0);
    return argsBuffer!=0;
}

enum { RoleCount=8 };
static ID3D11PixelShader *overridePS[GGrid*RoleCount],*candidatePS[GGrid*RoleCount];
static ID3D11PixelShader *passShader(int slot,int role,ID3D11PixelShader *fallback) {
    ID3D11PixelShader *custom=slot>=0?overridePS[slot*RoleCount+role]:0;
    return custom?custom:fallback;
}

static const char *graphShaders(const char *text,UINT size,int validateOnly,int simulation,float seconds)
{
    static const char *names[]={"generateCS","surfaceVS","surfacePS","layerPS","solveCS"};
    ID3DBlob *code[5]={0};
    ID3D11ComputeShader *cs=0,*solver=0;
    ID3D11VertexShader *vs=0;
    ID3D11PixelShader *ps=0,*fs=0;
    const char *error=0;
    static const char *entries[]={"finishPS","bloomPS","reducePS","expandPS","lensPS","dofPS","bouncePS","combineBouncePS"};
    int j;
    UINT cursor=0,total=size;
    while(cursor<total && text[cursor]) cursor++;
    size=cursor;
    while(cursor<total) {
        UINT slot,role,begin;
        ID3DBlob *blob=0;
        if(total-cursor<4) {error="Invalid pass header";goto done;}
        slot=(unsigned char)text[cursor+1];role=(unsigned char)text[cursor+2];
        if(role>=RoleCount || slot>=GGrid) {error="Invalid post pass";goto done;}
        cursor+=3;begin=cursor;
        while(cursor<total && text[cursor]) cursor++;
        if(diagnostic) {ID3D10Blob_Release(diagnostic);diagnostic=0;}
        if(FAILED(D3DCompile(text+begin,cursor-begin,"Post FX",0,0,entries[role],"ps_5_0",
                             D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&blob,&diagnostic))) {
            error=diagnostic?(const char*)ID3D10Blob_GetBufferPointer(diagnostic):"Pass compilation failed";
            goto done;
        }
        if(!validateOnly && FAILED(ID3D11Device_CreatePixelShader(device,ID3D10Blob_GetBufferPointer(blob),
                ID3D10Blob_GetBufferSize(blob),0,&candidatePS[slot*RoleCount+role]))) error="Cannot create post shader";
        ID3D10Blob_Release(blob);
        if(error) goto done;
    }
    for(j=0;j<4+(simulation!=0);j++) {
        if(diagnostic) { ID3D10Blob_Release(diagnostic); diagnostic=0; }
        if(FAILED(D3DCompile(text,size,"GPU grid",0,0,names[j],(j==0 || j==4)?"cs_5_0":j==1?"vs_5_0":"ps_5_0",
                             D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&code[j],&diagnostic))) {
            error=diagnostic?(const char*)ID3D10Blob_GetBufferPointer(diagnostic):"Shader compilation failed";
            goto done;
        }
    }
    if(validateOnly) goto done;
    if((simulation && (!initSimulation(simulation,seconds) || FAILED(ID3D11Device_CreateComputeShader(device,
            ID3D10Blob_GetBufferPointer(code[4]),ID3D10Blob_GetBufferSize(code[4]),0,&solver)))) ||
       FAILED(ID3D11Device_CreateComputeShader(device,ID3D10Blob_GetBufferPointer(code[0]),ID3D10Blob_GetBufferSize(code[0]),0,&cs)) ||
       FAILED(ID3D11Device_CreateVertexShader(device,ID3D10Blob_GetBufferPointer(code[1]),ID3D10Blob_GetBufferSize(code[1]),0,&vs)) ||
       FAILED(ID3D11Device_CreatePixelShader(device,ID3D10Blob_GetBufferPointer(code[2]),ID3D10Blob_GetBufferSize(code[2]),0,&ps)) ||
       FAILED(ID3D11Device_CreatePixelShader(device,ID3D10Blob_GetBufferPointer(code[3]),ID3D10Blob_GetBufferSize(code[3]),0,&fs))) {
        if(solver) ID3D11ComputeShader_Release(solver);
        if(cs) ID3D11ComputeShader_Release(cs);
        if(vs) ID3D11VertexShader_Release(vs);
        if(ps) ID3D11PixelShader_Release(ps);
        if(fs) ID3D11PixelShader_Release(fs);
        error="Could not create Direct3D shaders";goto done;
    }
    if(generator) {
        ID3D11ComputeShader_Release(generator);ID3D11VertexShader_Release(surface);
        ID3D11PixelShader_Release(shade);ID3D11PixelShader_Release(layer);
    }
    if(simKernel) ID3D11ComputeShader_Release(simKernel);
    resetHistory();
    bodyStride=simulation;
    simKernel=solver;
    ready=0;
    generator=cs;surface=vs;shade=ps;layer=fs;
done:
    for(j=0;j<GGrid*RoleCount;j++) {
        if(!error && !validateOnly) {
            if(overridePS[j]) ID3D11PixelShader_Release(overridePS[j]);
            overridePS[j]=candidatePS[j];
        } else if(candidatePS[j]) ID3D11PixelShader_Release(candidatePS[j]);
        candidatePS[j]=0;
    }
    for(j=0;j<5;j++) if(code[j]) ID3D10Blob_Release(code[j]);
    return error;
}

static void bindGraphPass(int x,int y,int z,float w)
{
    frame.pass=four(vec((float)x,(float)y,(float)z),(float)w);
    ID3D11DeviceContext_UpdateSubresource(ctx,(ID3D11Resource*)constants,0,0,&frame,0,0);
}

#ifdef STRATA_EDITOR
#include "editor/monitor.h"
#else
#define stamp(slot,end) ((void)0)
#endif
static void drawLayerSamples(int op,Target *dest,Target *src,int samples)
{
    ID3D11ShaderResourceView *none=0;
    stamp(op,0);
    bindGraphPass(op,samples,src!=0,0);
    ID3D11DeviceContext_OMSetRenderTargets(ctx,1,&dest->rt,0);
    if(src) ID3D11DeviceContext_PSSetShaderResources(ctx,7,1,&src->srv);
    ID3D11DeviceContext_VSSetShader(ctx,screenVS,0,0);
    ID3D11DeviceContext_PSSetShader(ctx,layer,0,0);
    ID3D11DeviceContext_Draw(ctx,3,0);
    ID3D11DeviceContext_PSSetShaderResources(ctx,7,1,&none);
    stamp(op,1);
}

static void drawLayer(int op,Target *dest,Target *src) {drawLayerSamples(op,dest,src,0);}

static void copyItems(ItemBuffer *to,ItemBuffer *from,int count) {
    D3D11_BOX range={0,0,0,0,1,1};
    range.right=count*32;
    ID3D11DeviceContext_CopySubresourceRegion(ctx,(ID3D11Resource*)to->buffer,0,0,0,0,
                                             (ID3D11Resource*)from->buffer,0,&range);
}
static void runKernel(ItemBuffer *out,ItemBuffer *src,int count) {
    ID3D11ShaderResourceView *none=0;
    ID3D11UnorderedAccessView *nullView=0;
    if(src) ID3D11DeviceContext_CSSetShaderResources(ctx,4,1,&src->srv);
    ID3D11DeviceContext_CSSetShader(ctx,generator,0,0);
    ID3D11DeviceContext_CSSetUnorderedAccessViews(ctx,0,1,&out->uav,0);
    ID3D11DeviceContext_Dispatch(ctx,(count+63)/64,1,1);
    ID3D11DeviceContext_CSSetUnorderedAccessViews(ctx,0,1,&nullView,0);
    ID3D11DeviceContext_CSSetShaderResources(ctx,4,1,&none);
}
static unsigned generatedColumns;
static void graphGeometry(const GpuOp *ops,int overlay)
{
    static unsigned short idx[64*64*6];
    ID3D11ShaderResourceView *none=0;
    ID3D11UnorderedAccessView *nullView=0;
    ItemBuffer *published[GCols]={0};
    int lengths[GCols]={0};
    int i,c,backgroundReady=0;
    if(!overlay) {
        ID3D11DeviceContext_OMSetRenderTargets(ctx,1,&scene.rt,depth);
        ID3D11DeviceContext_PSSetShader(ctx,shade,0,0);
    }
    for(c=0;c<GCols;c++) {
        int mesh=-1,mat=-1,count=0,ping=0,advanced=0;
        ItemBuffer *input=0;
        for(i=c;i<GGrid;i+=GCols) {
            const GpuOp *op=ops+i;
#ifdef STRATA_EDITOR
            int streamOp=op->kind==Generate || op->kind==Modify ||
                op->kind==Dispatch || op->kind==Feedback || op->kind==Particles ||
                op->kind==Store || op->kind==Draw || op->kind==Indirect || op->kind==Ribbon;
            int timed=!overlay && recording && streamOp;
            if(timed) stamp(i,0);
#endif
            if(op->kind==Surface) mesh=i;
            if(op->kind==Material) mat=i;
            if(op->kind==LoadBuffer) {input=published[op->count];count=lengths[op->count];}
            if(op->kind==Store) {
                int n=(int)op->aim[0];
                publish(16+n,0);
                copyItems(&savedItems[n],input,count);
                storedCount[n]=count;
                publish(16+n,savedItems[n].srv);
            }
            if(op->kind==Recall) {
                int n=(int)op->aim[0];
                input=&savedItems[n];count=storedCount[n];
            }
            if(op->kind==Feedback || op->kind==Particles) {
                int n=(int)op->aim[0];
                float now=displayTime,dt=now-lastTick[n];
                int resetStep=lastTick[n]<0 || dt<0 || dt>.25f;
                count=op->count;input=&persistent[n];
                advanced=overlay!=1 && (resetStep || dt>0);
                if(advanced) {
                    ItemBuffer *out=&streams[c][ping];
                    float sampleTime=frame.eye.w;
                    frame.eye.w=now;
                    bindGraphPass(i,count,!resetStep,resetStep?0:dt);
                    frame.eye.w=sampleTime;
                    runKernel(out,resetStep?0:input,count);
                    copyItems(input,out,count);
                    lastTick[n]=now;
                }
            }
            if(op->kind==Modify && op->aim[1]>0) {
                int pass,j,last=(int)op->aim[2],loops=(int)op->aim[1];
                ItemBuffer *feedbackTarget=op->aim[3]!=0?input:0;
                // A paused frame, extra shutter sample or shadow view must
                // reuse the committed result, never step the simulation again.
                if(!feedbackTarget || advanced) {
                    for(pass=0;pass<loops;pass++) for(j=i;j<=last;j+=GCols) {
                        ItemBuffer *out=&streams[c][ping];
                        ping^=1;
                        bindGraphPass(j,count,1,(float)pass);
                        runKernel(out,input,count);
                        input=out;
#ifdef STRATA_EDITOR
                        if(!overlay && j==watched && pass==loops-1) inspectItems(input->buffer,count);
#endif
                    }
                    if(feedbackTarget) copyItems(feedbackTarget,input,count);
                }
#ifdef STRATA_EDITOR
                else if(!overlay && watched>=i && watched<=last && (watched-i)%GCols==0)
                    inspectItems(input->buffer,count);
                if(timed) stamp(i,1);
#endif
                i=last;
                continue;
            }
            if(op->kind==Generate || op->kind==Modify || op->kind==Dispatch) {
                ItemBuffer *out=&streams[c][ping];
                ping^=1;
                if(op->kind!=Modify) count=op->count;
                bindGraphPass(i,count,op->kind==Dispatch?-1:op->kind==Modify,0);
                if(op->kind!=Generate || !op->ease || !(generatedColumns & (1u<<c))) {
                    runKernel(out,op->kind==Modify?input:0,count);
                    if(op->kind==Generate && op->ease) generatedColumns|=1u<<c;
                }
                input=out;
            }
            if(op->kind==Ribbon && overlay!=2) {
                bindGraphPass(i,count,-op->count,0);
                if(!overlay) {
                    ID3D11DeviceContext_OMSetBlendState(ctx,additive,0,~0u);
                    ID3D11DeviceContext_OMSetDepthStencilState(ctx,readDepth,0);
                }
                ID3D11DeviceContext_IASetPrimitiveTopology(ctx,D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
                ID3D11DeviceContext_VSSetShaderResources(ctx,4,1,&input->srv);
                ID3D11DeviceContext_VSSetShader(ctx,surface,0,0);
                ID3D11DeviceContext_DrawInstanced(ctx,2*(op->count+1),count,0,0);
                ID3D11DeviceContext_VSSetShaderResources(ctx,4,1,&none);
                ID3D11DeviceContext_IASetPrimitiveTopology(ctx,D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
                if(!overlay) {
                    ID3D11DeviceContext_OMSetBlendState(ctx,0,0,~0u);
                    ID3D11DeviceContext_OMSetDepthStencilState(ctx,0,0);
                }
            }
            if(op->kind==Draw || op->kind==Indirect) {
                ItemBuffer *drawInput=input;
                int w=ops[mesh].count;
                int blend=mat<0?BlendOpaque:ops[mat].count;
                int screen=op->kind==Draw ? op->ease : 0;
                if(screen) {
                    static const float clear[4]={0};
                    Target *target=canvases+screen-1;
                    if(overlay) continue;
                    publish(24+screen-1,0);
                    ID3D11DeviceContext_ClearRenderTargetView(ctx,target->rt,clear);
                    ID3D11DeviceContext_OMSetRenderTargets(ctx,1,&target->rt,0);
                    ID3D11DeviceContext_OMSetBlendState(ctx,screenAdd,0,~0u);
                    blend=0;
                }
                if(blend && overlay==2) continue; // Transparent geometry casts no opaque shadow.
                if(blend && !overlay) {
                    if(!backgroundReady) {
                        // One copy per sample, shared by every sprite and refractive surface.
                        ID3D11Resource *src,*dst;
                        ID3D11DeviceContext_OMSetRenderTargets(ctx,0,0,0);
                        ID3D11RenderTargetView_GetResource(scene.rt,&src);
                        ID3D11RenderTargetView_GetResource(mirror.rt,&dst);
                        ID3D11DeviceContext_CopyResource(ctx,dst,src);
                        ID3D11Resource_Release(src);
                        ID3D11Resource_Release(dst);
                        ID3D11DeviceContext_OMSetRenderTargets(ctx,1,&scene.rt,depth);
                        ID3D11DeviceContext_PSSetShaderResources(ctx,7,1,&mirror.srv);
                        backgroundReady=1;
                    }
                    ID3D11DeviceContext_OMSetBlendState(ctx,materialBlend[blend],0,~0u);
                    ID3D11DeviceContext_OMSetDepthStencilState(ctx,readDepth,0);
                }
                if(w<=64 && resolution[c]!=w) {
                    int x,y,j,k=0;
                    for(y=0;y<w;y++) for(x=0;x<w;x++) for(j=0;j<6;j++) {
                        int q=quad[j];
                        idx[k++]=(unsigned short)((y+(q>=2))*(w+1)+x+(q==1||q==2));
                    }
                    ID3D11DeviceContext_UpdateSubresource(ctx,(ID3D11Resource*)indices[c],0,0,idx,0,0);
                    resolution[c]=w;
                }
                if(op->kind==Indirect) {
                    UINT args[5]={0};
                    args[0]=6u*w*w;
                    ID3D11DeviceContext_UpdateSubresource(ctx,(ID3D11Resource*)indirectArgs,0,0,args,0,0);
                    bindGraphPass(i,count,2,0);
                    ID3D11DeviceContext_CSSetUnorderedAccessViews(ctx,2,1,&indirectUav,0);
                    runKernel(&compacted,input,count);
                    ID3D11DeviceContext_CSSetUnorderedAccessViews(ctx,2,1,&nullView,0);
                    drawInput=&compacted;
                }
                bindGraphPass(mesh,screen ? -count : count,w,(float)mat);
                ID3D11DeviceContext_VSSetShaderResources(ctx,4,1,&drawInput->srv);
                ID3D11DeviceContext_VSSetShader(ctx,surface,0,0);
                if(w>64) {
                    // Expand quads in the vertex shader without allocating a dense index buffer.
                    if(op->kind==Indirect) ID3D11DeviceContext_DrawInstancedIndirect(ctx,indirectArgs,0);
                    else ID3D11DeviceContext_DrawInstanced(ctx,6u*w*w,count,0,0);
                } else {
                    ID3D11DeviceContext_IASetIndexBuffer(ctx,indices[c],DXGI_FORMAT_R16_UINT,0);
                    if(op->kind==Indirect) ID3D11DeviceContext_DrawIndexedInstancedIndirect(ctx,indirectArgs,0);
                    else ID3D11DeviceContext_DrawIndexedInstanced(ctx,6*w*w,count,0,0,0);
                }
                ID3D11DeviceContext_VSSetShaderResources(ctx,4,1,&none);
                if(screen) {
                    ID3D11DeviceContext_OMSetRenderTargets(ctx,1,&scene.rt,depth);
                    ID3D11DeviceContext_OMSetBlendState(ctx,0,0,~0u);
                    publish(24+screen-1,canvases[screen-1].srv);
                }
                if(blend && !overlay) {
                    ID3D11DeviceContext_OMSetBlendState(ctx,0,0,~0u);
                    ID3D11DeviceContext_OMSetDepthStencilState(ctx,0,0);
                }
            }
#ifdef STRATA_EDITOR
            if(timed) stamp(i,1);
            if(!overlay && (op->kind==Draw || op->kind==Indirect || op->kind==Ribbon))
                capturePass(i,op->kind==Draw && op->ease ? canvases+op->ease-1 : &scene);
            if(!overlay && i==watched && input && (streamOp || op->kind==LoadBuffer || op->kind==Recall))
                inspectItems(input->buffer,count);
#endif
        }
        published[c]=input;lengths[c]=count;
    }
    if(backgroundReady) ID3D11DeviceContext_PSSetShaderResources(ctx,7,1,&none);
}

#include "sun.h"
// A Scene Color starts a vertical post chain. Named snapshots can feed later columns.
static int postSlot(const GpuOp *ops,int i) {
    for(i-=GCols;i>=0;i-=GCols) {
        if(ops[i].kind==FxOutput) return 0;
        if(ops[i].kind==FxScene) return 1;
    }
    return 0;
}
static void saveImage(const GpuOp *ops,int i,Target *current) {
        int n=(int)ops[i].aim[0];
        ID3D11Resource *src,*dst;
        stamp(i,0);
        ID3D11DeviceContext_OMSetRenderTargets(ctx,0,0,0);
        ID3D11RenderTargetView_GetResource(current->rt,&src);
        ID3D11RenderTargetView_GetResource(canvases[n].rt,&dst);
        ID3D11DeviceContext_CopyResource(ctx,dst,src);
        ID3D11Resource_Release(src);ID3D11Resource_Release(dst);
        publish(24+n,canvases[n].srv);
        stamp(i,1);

}
static HRESULT composite(const GpuOp *ops) {
    int i,c,j,k,active,kind,displaySlot=-1,viewMode=(int)frame.grading.w;
    Target *current=&scene,*next;
    ID3D11ShaderResourceView *none=0;
    ID3D11DeviceContext_IASetInputLayout(ctx,0);
    ID3D11DeviceContext_VSSetShader(ctx,screenVS,0,0);
    viewport(WIDTH,HEIGHT);
    if(viewMode==1 || viewMode==4) goto display;
    for(active=1;;active++) {
        for(c=0;c<GGrid;c++) if(ops[c].kind==FxScene && ops[c].count==active) break;
        if(c==GGrid) break;
        current=&scene;
        // A branch must not inherit the previous branch's bright-pass settings.
        frame.fx[5]=.92f;frame.fx[6]=.55f;frame.fx[7]=.71f;
        for(j=c;j<GGrid;j+=GCols) {
            kind=ops[j].kind;
            if(j!=c && kind==FxScene) break;
            if(kind==FxOutput) {
                displaySlot=j;
#ifdef STRATA_EDITOR
                capturePass(j,current);
#endif
                goto display;
            }
            next=current==&focused?&mirror:&focused;
            if(kind==Snapshot) saveImage(ops,j,current);
            if(kind==Filter) {drawLayer(j,next,current);current=next;}
            if(kind>=FxFocus && kind<=FxFringe && kind!=FxShutter) {
                if(kind==FxTone && viewMode==8) goto display;
                for(k=0;k<4;k++) frame.fx[4*(kind-FxFocus)+k]=ops[j].arg[k];
                if(kind==FxFringe) frame.fx[11]=ops[j].aim[0];
                if(ops[j].aim[1]>=1 && ops[j].aim[1]<=5) {
                    int field=(int)ops[j].aim[1],port=(int)ops[j].aim[2];
                    int index=field==5?11:4*(kind-FxFocus)+field-1;
                    float signals[]={frame.effects.x,frame.effects.y,frame.effects.z,frame.effects.w,
                        frame.grading.x,frame.grading.y,frame.grading.z,frame.weather.x,
                        frame.weather.y,frame.weather.z,frame.weather.w};
                    if(port>=0 && port<11) {
                        float value=frame.fx[index]*signals[port]*ops[j].aim[3];
                        frame.fx[index]=clamp(value,fxLo[index],fxHi[index]);
                    }
                }
                frame.pass.z=22*frame.effects.w;
                frame.pass.w=(float)kind;
                if(kind==FxFocus) {
                    frame.quality.x=(float)ops[j].count;
                    frame.pass.w=-1;
                    post(next,current,0,passShader(j,5,dofPS),1.f/WIDTH,1.f/HEIGHT);
                } else {
                    if(kind==FxLens || kind==FxBloom) {
                        for(i=0;i<Layers;i++) {
                            viewport(WIDTH>>(i+1),HEIGHT>>(i+1));
                            post(&down[i],i?&down[i-1]:current,0,i?passShader(j,2,reducePS):passShader(j,1,bloomPS),
                                 1.f/(WIDTH>>i),1.f/(HEIGHT>>i));
                        }
                        viewport(WIDTH/4,HEIGHT/4);
                        if(kind==FxLens) post(&optics,&down[1],down[2].srv,passShader(j,4,lensPS),4.f/WIDTH,4.f/HEIGHT);
                        for(i=Layers-2;i>=0;i--) {
                            viewport(WIDTH>>(i+1),HEIGHT>>(i+1));
                            post(&bloomUp[i],&down[i],i==Layers-2?down[i+1].srv:bloomUp[i+1].srv,
                                 passShader(j,3,expandPS),1.f/(WIDTH>>(i+2)),1.f/(HEIGHT>>(i+2)));
                        }
                        viewport(WIDTH,HEIGHT);
                        ID3D11DeviceContext_PSSetShaderResources(ctx,3,1,&optics.srv);
                        ID3D11DeviceContext_PSSetShaderResources(ctx,10,1,&down[0].srv);
                    }
#ifdef STRATA_EDITOR
                    if((kind==FxBloom || kind==FxLens) && ops[j].ease>0) {
                        int def=ops[j].ease-1;
                        captureLevel(def+GCols,&down[0],1);
                        captureLevel(def+2*GCols,&down[1],2);
                        captureLevel(def+3*GCols,kind==FxLens?&optics:&bloomUp[0],kind==FxLens?2:1);

                    }
#endif
                    post(next,current,(kind==FxLens || kind==FxBloom)?bloomUp[0].srv:0,passShader(j,0,finishPS),1.f/WIDTH,1.f/HEIGHT);
                    ID3D11DeviceContext_PSSetShaderResources(ctx,3,1,&none);
                    ID3D11DeviceContext_PSSetShaderResources(ctx,10,1,&none);
                }
                current=next;
#ifdef STRATA_EDITOR
                if((kind==FxBloom || kind==FxLens) && ops[j].ease>0)
                    capturePass(ops[j].ease-1+4*GCols,current);
#endif
                if((kind==FxFocus && (viewMode==5 || viewMode==6)) ||
                   (kind==FxBloom && (viewMode==2 || viewMode==7)) ||
                   (kind==FxLens && (viewMode==3 || viewMode==9)) ||
                   (kind==FxFringe && viewMode==10)) goto display;
            }
#ifdef STRATA_EDITOR
            if((kind>=FxFocus && kind<=FxScene) || kind==Filter || kind==Snapshot) capturePass(j,current);
#endif
        }
    }
display:
    frame.pass.w=FxOutput;
    post(&output,current,0,passShader(displaySlot,0,finishPS),1.f/WIDTH,1.f/HEIGHT);
    frame.pass.w=-1;
    return S_OK;
}

static HRESULT renderSample(float t,const GpuOp *ops,const float *curve,int sample,int samples)
{
    static const float black[]={0,0,0,60},white[]={1,1,1,1};
    static Four args[GSize];
    ID3D11ShaderResourceView *none=0;
    int i,active,pixels=512;
    GpuOp pose;
    Vec eye=vec(0,0,-6),fw,right;
    float lens=2,focusOffset=0;
    Vec aim=vec(0,0,0);
    Target *current=&scene;
#if defined(STRATA_EDITOR) || PLAYER_KEYS
    int drewCave=0;
#endif
    if(!generator) return E_FAIL;
#ifdef STRATA_EDITOR
    // Reclaim large abandoned render targets before allocating the next graph.
    {
        int activeImages=0;
        for(i=0;i<GGrid;i++) if(ops[i].kind==Canvas || ops[i].kind==Snapshot || (ops[i].kind==Draw && ops[i].ease)) activeImages++;
        for(i=activeImages;i<GImages;i++) if(canvasWidth[i]) releaseCanvas(i);
    }
#endif
    for(i=0;i<GSize;i++) {
        const float *a=ops[i].arg;
        int kind=ops[i].kind,n;
        if(kind==Texture) pixels=ops[i].count;
        if(kind==Store && !ensureStream(&savedItems[(int)ops[i].aim[0]],ops[i].count)) return E_FAIL;
        if(kind==Indirect && (!ensureIndirect() || !ensureStream(&compacted,ops[i].count))) return E_FAIL;
        if(kind==Feedback || kind==Particles) {
            n=(int)ops[i].aim[0];
            if(persistent[n].capacity<ops[i].count) lastTick[n]=-1;
            if(!ensureStream(&persistent[n],ops[i].count)) return E_FAIL;
        }
        if(kind==Generate || kind==Modify || kind==Dispatch || kind==Feedback || kind==Particles)
            for(n=0;n<2;n++) if(!ensureStream(&streams[i%GCols][n],ops[i].count)) return E_FAIL;
        if(kind==Canvas && !ensureCanvas((int)ops[i].aim[0],ops[i].count,ops[i].count)) return E_FAIL;
        if(kind==Draw && ops[i].ease && !ensureCanvas(ops[i].ease-1,WIDTH,HEIGHT)) return E_FAIL;
        if(kind==Snapshot && !ensureCanvas((int)ops[i].aim[0],WIDTH,HEIGHT)) return E_FAIL;
        args[i]=four(vec(a[0],a[1],a[2]),a[3]);
    }
    if(!ensureCanvas(GImages,pixels,pixels)) return E_FAIL;
    active=cameraAt(ops,t*1000,&pose);
    if(active>=0) {
        const float* a=pose.arg;
        eye=vec(sine(a[1])*a[0],a[2],-cosine(a[1])*a[0]);
        lens=a[3];
        aim=vec(pose.aim[0],pose.aim[1],pose.aim[2]);
        focusOffset=pose.aim[3];
    }
    fw=unit(scale(eye,-1));right=unit(cross(vec(0,1,0),fw));
    frame.eye=four(add(eye,aim),t);frame.right=four(right,(float)WIDTH/HEIGHT);
    frame.up=four(cross(fw,right),maxf(.04f,root(dot(eye,eye))+focusOffset)*frame.grading.z);
    frame.forward=four(fw,lens*frame.grading.y);
    ID3D11DeviceContext_UpdateSubresource(ctx,(ID3D11Resource*)argsBuffer,0,0,args,0,0);
    ID3D11DeviceContext_CSSetConstantBuffers(ctx,0,1,&constants);
    ID3D11DeviceContext_CSSetConstantBuffers(ctx,1,1,&argsBuffer);
    ID3D11DeviceContext_VSSetConstantBuffers(ctx,1,1,&argsBuffer);
    ID3D11DeviceContext_PSSetConstantBuffers(ctx,1,1,&argsBuffer);
    ID3D11DeviceContext_IASetInputLayout(ctx,0);
    ID3D11DeviceContext_ClearRenderTargetView(ctx,scene.rt,black);
    ID3D11DeviceContext_ClearRenderTargetView(ctx,generatedImage.rt,white);
    ID3D11DeviceContext_ClearDepthStencilView(ctx,depth,D3D11_CLEAR_DEPTH,1,0);
    if(simKernel) {
        static Four last;
        for(i=0;i<GSize;i++) if(ops[i].kind==Pbd) {
            Four a=args[i];
            if(last.x!=a.x || last.y!=a.y || last.z!=a.z || last.w!=a.w) ready=0;
            last=a;
        }
#ifdef STRATA_EDITOR
        int solver=0;
        while(solver<GGrid && ops[solver].kind!=Pbd) ++solver;
        if(solver<GGrid) stamp(solver,0);
#endif
        simulate(t,curve,simKernel);
#ifdef STRATA_EDITOR
        if(solver<GGrid) stamp(solver,1);
#endif
        ID3D11DeviceContext_CSSetShaderResources(ctx,8,1,&bodyView);
        ID3D11DeviceContext_VSSetShaderResources(ctx,8,1,&bodyView);
        ID3D11DeviceContext_PSSetShaderResources(ctx,8,1,&bodyView);
    }
    viewport(pixels,pixels);
    for(i=0;i<GSize;i++) if(ops[i].kind==Texture) drawLayer(i,&generatedImage,0);
    ID3D11DeviceContext_OMSetRenderTargets(ctx,1,&scene.rt,0);
    ID3D11DeviceContext_PSSetShaderResources(ctx,6,1,&generatedImage.srv);
    ID3D11DeviceContext_VSSetShaderResources(ctx,6,1,&generatedImage.srv);
    ID3D11DeviceContext_CSSetShaderResources(ctx,6,1,&generatedImage.srv);


    for(i=0;i<GGrid;i++) if(ops[i].kind==Canvas) {
        int n=(int)ops[i].aim[0];
        viewport(ops[i].count,ops[i].count);
        drawLayer(i,&canvases[n],0);
        ID3D11DeviceContext_OMSetRenderTargets(ctx,1,&scene.rt,0);
        publish(24+n,canvases[n].srv);
    }
    viewport(WIDTH,HEIGHT);
    for(i=0;i<GSize;i++) if(ops[i].kind==Backdrop) {
        drawLayer(i,&scene,0);
#ifdef STRATA_EDITOR
        capturePass(i,&scene);
#endif
    }
    for(i=0;i<GGrid;i++) if(ops[i].kind==Cave) {
        stamp(i,0);
        if(!drawCave(t,active<0)) return E_FAIL;
        ID3D11DeviceContext_IASetInputLayout(ctx,0);
        ID3D11DeviceContext_PSSetShaderResources(ctx,0,1,&none);
        ID3D11DeviceContext_PSSetShaderResources(ctx,2,1,&none);
        stamp(i,1);
#if defined(STRATA_EDITOR) || PLAYER_KEYS
        drewCave=1;
#endif
#ifdef STRATA_EDITOR
        capturePass(i,&scene);
#endif
    }
    generatedColumns=0;
    if(!lightGeometry(ops)) return E_FAIL;
    for(i=0;i<GGrid;i++) if(ops[i].kind==Snapshot) {
        if(!postSlot(ops,i)) saveImage(ops,i,current);
    } else if(ops[i].kind==BounceGI && ops[i].arg[0]>0) {
        Target *next=current==&scene?&mirror:&scene;
        stamp(i,0);
        frame.quality=four(vec(frame.quality.x,ops[i].arg[0],ops[i].arg[1]),ops[i].arg[2]);
        frame.pass.z=ops[i].arg[3];
        ID3D11DeviceContext_VSSetShader(ctx,screenVS,0,0);
        viewport(WIDTH/2,HEIGHT/2);
        post(&down[0],current,0,passShader(i,6,bouncePS),1.f/WIDTH,1.f/HEIGHT);
        viewport(WIDTH,HEIGHT);
        post(next,current,down[0].srv,passShader(i,7,combineBouncePS),1.f/WIDTH,1.f/HEIGHT);
        frame.quality.y=0;
        current=next;
        stamp(i,1);
#ifdef STRATA_EDITOR
        capturePass(i,current);
        if(ops[i].ease>0) {
            captureLevel(ops[i].ease-1+GCols,&down[0],1);
            capturePass(ops[i].ease-1+2*GCols,current);
        }
#endif
    } else if((ops[i].kind==Filter && !postSlot(ops,i)) || ops[i].kind==Volume) {
        Target *next=current==&scene?&mirror:&scene;
        int volume=ops[i].kind==Volume;
        if(volume) ID3D11DeviceContext_PSSetShaderResources(ctx,11,2,sunMap);
        drawLayerSamples(i,next,current,volume?ops[i].count:0);
        if(volume) {
            ID3D11ShaderResourceView *empty[2]={0};
            ID3D11DeviceContext_PSSetShaderResources(ctx,11,2,empty);
        }
        current=next;
#ifdef STRATA_EDITOR
        capturePass(i,current);
#endif
    }
    if(current!=&scene) { Target old=scene;scene=mirror;mirror=old; }
    // Reuse the two scratch targets. Only the last sample runs DOF, bloom and presentation.
    if(samples>1) {
        Target old;
        if(!sample) {
            old=focused;focused=scene;scene=old;
        } else {
            ID3D11DeviceContext_IASetInputLayout(ctx,0);
            ID3D11DeviceContext_VSSetShader(ctx,screenVS,0,0);
            frame.timing.w=1.f/(sample+1);
            post(&mirror,&scene,focused.srv,resolvePS,1.f/WIDTH,1.f/HEIGHT);
            old=mirror;
            if(sample+1==samples) {mirror=scene;scene=old;}
            else {mirror=focused;focused=old;}
        }
    }
    if(sample+1==samples) {
#ifdef STRATA_EDITOR
    if(watched>=0 && watched<GGrid) {
        int kind=ops[watched].kind;
        if(kind==Texture) {
            stats.texture=generatedImage.srv;stats.width=stats.height=pixels;
        } else if(kind==Canvas || kind==Snapshot) {
            int n=(int)ops[watched].aim[0];
            stats.texture=canvases[n].srv;stats.width=canvasWidth[n];stats.height=canvasHeight[n];
        }
    }
    #endif
    frame.pass.w=-1;
    stamp(GGrid,0);
    composite(ops);
    stamp(GGrid,1);
#if defined(STRATA_EDITOR) || PLAYER_KEYS
    if(wireOpacity>0) {
        // Replay instance generation because later operators reuse the same buffers.
        // Simulation, filters and post run just once.
        beginWire();
        if(drewCave) {
            frame.pass.w=0;
            ID3D11DeviceContext_UpdateSubresource(ctx,(ID3D11Resource*)constants,0,0,&frame,0,0);
            ID3D11DeviceContext_IASetInputLayout(ctx,layout);
            ID3D11DeviceContext_VSSetShader(ctx,meshVS,0,0);
            drawTiles(caveSolid,caveGroups);drawMesh(cave,caveCount,1,0);
            ID3D11DeviceContext_IASetInputLayout(ctx,0);
        }
        graphGeometry(ops,1);
        endWire();
    }
#endif
    }
    for(i=0;i<GGrid;i++) if(ops[i].kind==Store || ops[i].kind==Canvas || ops[i].kind==Snapshot) publish((ops[i].kind==Store?16:24)+(int)ops[i].aim[0],0);
    ID3D11DeviceContext_PSSetShaderResources(ctx,6,1,&none);
    ID3D11DeviceContext_VSSetShaderResources(ctx,6,1,&none);
    ID3D11DeviceContext_CSSetShaderResources(ctx,6,1,&none);
    ID3D11DeviceContext_CSSetShaderResources(ctx,8,1,&none);
    ID3D11DeviceContext_VSSetShaderResources(ctx,8,1,&none);
    ID3D11DeviceContext_PSSetShaderResources(ctx,8,1,&none);
    return S_OK;
}

// Deterministic subpixel pattern and finite exposure, independent of preview FPS.
static HRESULT renderGraph(float t,const GpuOp *ops,const float *curve)
{
    int i,j,n;
    // Reset optical state for every frame, including bypassed operators.
    static const float baseline[FX_COUNT]=FX_DEFAULTS;
    setFx(baseline);
    frame.fx[24]=frame.fx[26]=frame.fx[27]=frame.fx[21]=0;
    frame.fx[25]=1;
    for(i=0;i<GGrid;i++) {
        if(ops[i].kind==FxShutter) for(j=0;j<4;j++) frame.fx[24+j]=ops[i].arg[j];
        if(ops[i].kind==FxFinish) frame.fx[21]=ops[i].arg[1];
    }
    n=(int)clamp(frame.fx[25]+.5f,1,8);
    float start=maxf(0,t-clamp(frame.fx[24],0,50)*.001f);
    int stride=n==4?3:n==5?2:n==6?5:n==7?3:n==8?3:1;
    displayTime=t;
#ifdef STRATA_EDITOR
    int monitorSlot=watched,profile=recording;
#endif
#if defined(STRATA_EDITOR) || PLAYER_KEYS
    if(wireOpacity>0) n=1;
#endif
    // A held shot ends in a cut. Never integrate a different shot into it.
    if(n>1 && start<t) {
        GpuOp prior;
        for(j=GGrid;j<GSize;j++) if(ops[j].kind==Camera && ops[j].count>start*1000 && ops[j].count<=t*1000) {
            int k=cameraAt(ops,ops[j].count-.5f,&prior);
            if(k<0 || prior.ease==HoldKey) start=ops[j].count*.001f;
        }
    }
    for(i=0;i<n;i++) {
        HRESULT hr;
        float when=i+1==n?t:mix(start,t,(float)i/(n-1));
        frame.timing.y=((2*i+1.f)/n-1.f)/WIDTH;
        frame.timing.z=((2*((i*stride+n/2)%n)+1.f)/n-1.f)/HEIGHT;
#ifdef STRATA_EDITOR
        watched=i+1==n?monitorSlot:-1;
        recording=i+1==n?profile:0;
#endif
        hr=renderSample(when,ops,curve,i,n);
#ifdef STRATA_EDITOR
        watched=monitorSlot;recording=profile;
#endif
        if(FAILED(hr)) return hr;
    }
    return S_OK;
}
