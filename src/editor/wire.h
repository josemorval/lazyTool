// Editor and interactive player. Reuse the opaque depth buffer and blend over the finished image.
static ID3D11RasterizerState *wireRaster,*solidRaster;
static ID3D11BlendState *wireBlend;
static ID3D11PixelShader *wireShader;
static ID3D11DepthStencilState *readDepth;
static float wireOpacity;

void previewWire(float opacity) { wireOpacity=opacity; }

static int initWire(void)
{
    D3D11_RASTERIZER_DESC raster={0};
    static D3D11_BLEND_DESC blend;
    D3D11_RENDER_TARGET_BLEND_DESC *rt=&blend.RenderTarget[0];
    ID3DBlob *code=0;
    HRESULT hr;
    static const char ps[]="float4 main():SV_Target{return float4(.10,1,.79,1);}";
    ID3D11DeviceContext_RSGetState(ctx,&solidRaster);
    raster.FillMode=D3D11_FILL_WIREFRAME;
    raster.CullMode=D3D11_CULL_NONE;
    raster.DepthClipEnable=TRUE;
    raster.ScissorEnable=TRUE;
    raster.DepthBias=-2;
    raster.SlopeScaledDepthBias=-.65f;
    rt->BlendEnable=TRUE;
    rt->SrcBlend=D3D11_BLEND_BLEND_FACTOR;
    rt->DestBlend=D3D11_BLEND_INV_BLEND_FACTOR;
    rt->SrcBlendAlpha=D3D11_BLEND_ONE;
    rt->DestBlendAlpha=D3D11_BLEND_ZERO;
    rt->BlendOp=rt->BlendOpAlpha=D3D11_BLEND_OP_ADD;
    rt->RenderTargetWriteMask=7;
    if(FAILED(ID3D11Device_CreateRasterizerState(device,&raster,&wireRaster)) ||
       FAILED(ID3D11Device_CreateBlendState(device,&blend,&wireBlend)) ||
       FAILED(D3DCompile(ps,sizeof(ps)-1,0,0,0,"main","ps_5_0",0,0,&code,0))) return 0;
    hr=ID3D11Device_CreatePixelShader(device,ID3D10Blob_GetBufferPointer(code),
                                     ID3D10Blob_GetBufferSize(code),0,&wireShader);
    ID3D10Blob_Release(code);
    return SUCCEEDED(hr);
}

static void beginWire(void)
{
    float factor[]={wireOpacity,wireOpacity,wireOpacity,1};
    LONG inset=(LONG)(HEIGHT*(.5f-frame.fx[23])+.5f);
    D3D11_RECT bounds={0,inset,WIDTH,HEIGHT-inset};
    ID3D11DeviceContext_RSSetScissorRects(ctx,1,&bounds);
    ID3D11DeviceContext_RSSetState(ctx,wireRaster);
    ID3D11DeviceContext_OMSetRenderTargets(ctx,1,&output.rt,depth);
    ID3D11DeviceContext_OMSetBlendState(ctx,wireBlend,factor,~0u);
    ID3D11DeviceContext_OMSetDepthStencilState(ctx,readDepth,0);
    ID3D11DeviceContext_PSSetShader(ctx,wireShader,0,0);
}

static void endWire(void)
{
    ID3D11DeviceContext_RSSetState(ctx,solidRaster);
    ID3D11DeviceContext_OMSetBlendState(ctx,0,0,~0u);
    ID3D11DeviceContext_OMSetDepthStencilState(ctx,0,0);
}
