#pragma once
enum { SunSize=1536 };
static ID3D11DepthStencilView *sunDepth[2];
static ID3D11ShaderResourceView *sunMap[2];
static ID3D11SamplerState *sunSampler;

static int ensureSun(int slot)
{
    D3D11_TEXTURE2D_DESC td={0};
    D3D11_DEPTH_STENCIL_VIEW_DESC ds={0};
    D3D11_SHADER_RESOURCE_VIEW_DESC sr={0};
    ID3D11Texture2D *tex;
    HRESULT hr;
    if(sunMap[slot]) return 1;
    if(!sunSampler) {
        D3D11_SAMPLER_DESC ss={0};
        ss.Filter=D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
        ss.AddressU=ss.AddressV=ss.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
        ss.ComparisonFunc=D3D11_COMPARISON_LESS_EQUAL;
        if(FAILED(ID3D11Device_CreateSamplerState(device,&ss,&sunSampler))) return 0;
    }
    td.Width=td.Height=SunSize;
    td.ArraySize=td.MipLevels=td.SampleDesc.Count=1;
    td.Format=DXGI_FORMAT_R32_TYPELESS;
    td.BindFlags=D3D11_BIND_DEPTH_STENCIL|D3D11_BIND_SHADER_RESOURCE;
    ds.Format=DXGI_FORMAT_D32_FLOAT;
    ds.ViewDimension=D3D11_DSV_DIMENSION_TEXTURE2D;
    sr.Format=DXGI_FORMAT_R32_FLOAT;
    sr.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2D;
    sr.Texture2D.MipLevels=1;
    if(FAILED(ID3D11Device_CreateTexture2D(device,&td,0,&tex))) return 0;
    hr=ID3D11Device_CreateDepthStencilView(device,(ID3D11Resource*)tex,&ds,&sunDepth[slot]);
    if(SUCCEEDED(hr)) {
        hr=ID3D11Device_CreateShaderResourceView(device,(ID3D11Resource*)tex,&sr,&sunMap[slot]);
        if(FAILED(hr)) ID3D11DepthStencilView_Release(sunDepth[slot]);
    }
    ID3D11Texture2D_Release(tex);
    return SUCCEEDED(hr);
}
static int lightGeometry(const GpuOp *ops)
{
    int i,n=0,slots[2];
    ID3D11ShaderResourceView *views[2]={0};
    frame.sun[0].dir.w=frame.sun[1].dir.w=0;
    for(i=0;i<GGrid && n<2;i++) if((ops[i].kind==Directional && ops[i].arg[2]>0) || (ops[i].kind==Spotlight && ops[i].arg[3]>0)) {
        const float *a=ops[i].arg,*rgb=ops[i].aim;
        float az=a[0]*.017453293f,el=a[1]*.017453293f;
        Vec dir=vec(sine(az)*cosine(el),sine(el),-cosine(az)*cosine(el));
        Vec tangent=vec(cosine(az),0,sine(az));
        Sun *s=&frame.sun[n];
        if(ops[i].kind==Spotlight) {
            Vec pos=vec(a[0],a[1],a[2]);
            float halfAngle=ops[i].count*.00872664626f;
            dir=unit(sub(pos,vec(rgb[0],rgb[1],rgb[2])));
            tangent=unit(cross(dir,dir.y*dir.y>.999f?vec(0,0,1):vec(0,1,0)));
            s->spot=four(pos,cosine(halfAngle)/sine(halfAngle));
            s->dir=four(dir,a[3]);
            s->right=four(tangent,1);
            s->up=four(cross(tangent,dir),rgb[3]);
            s->tint=four(vec(1,1,1),1.25f);
            slots[n++]=i;
            continue;
        }
        s->spot.w=0;
        s->dir=four(dir,a[2]);
        s->right=four(tangent,1.f/ops[i].count);
        s->up=four(cross(tangent,dir),a[3]);
        s->tint=four(vec(rgb[0],rgb[1],rgb[2]),rgb[3]);
        slots[n++]=i;
    }
    if(n) {
        for(i=0;i<n;i++) if(frame.sun[i].up.w>0 && !ensureSun(i)) return 0;
        viewport(SunSize,SunSize);
        ID3D11DeviceContext_PSSetShader(ctx,0,0,0);
        for(i=0;i<n;i++) if(frame.sun[i].up.w>0) {
            stamp(slots[i],0);
            frame.quality.y=(float)(i+1);
            ID3D11DeviceContext_ClearDepthStencilView(ctx,sunDepth[i],D3D11_CLEAR_DEPTH,1,0);
            ID3D11DeviceContext_OMSetRenderTargets(ctx,0,0,sunDepth[i]);
            graphGeometry(ops,2);
            views[i]=sunMap[i];
            stamp(slots[i],1);
        }
        frame.quality.y=0;
        viewport(WIDTH,HEIGHT);
        ID3D11DeviceContext_OMSetRenderTargets(ctx,0,0,0);
        ID3D11DeviceContext_PSSetSamplers(ctx,1,1,&sunSampler);
        ID3D11DeviceContext_PSSetShaderResources(ctx,11,2,views);
    }
    graphGeometry(ops,0);
    if(n) {
        views[0]=views[1]=0;
        ID3D11DeviceContext_PSSetShaderResources(ctx,11,2,views);
#ifdef STRATA_EDITOR
        for(i=0;i<n;i++) capturePass(slots[i],&scene);
#endif
    }
    return 1;
}
