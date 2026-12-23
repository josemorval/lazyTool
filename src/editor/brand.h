#pragma once
#include <wincodec.h>
#include <wrl/client.h>
using Microsoft::WRL::ComPtr;

static ComPtr<ID3D11ShaderResourceView> kitten, lettering;

static bool brandTexture(ID3D11Device* device, IWICImagingFactory* factory, int id,
                         UINT width, UINT height, ID3D11ShaderResourceView** view) {
    auto resource=FindResourceA(nullptr,MAKEINTRESOURCEA(id),RT_RCDATA);
    if(!resource) return false;
    auto bytes=static_cast<BYTE*>(LockResource(LoadResource(nullptr,resource)));
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICBitmapScaler> scaler;
    ComPtr<IWICFormatConverter> rgba;
    std::vector<BYTE> pixels(width*height*4);
    if(!bytes || FAILED(factory->CreateStream(&stream)) ||
       FAILED(stream->InitializeFromMemory(bytes,SizeofResource(nullptr,resource))) ||
       FAILED(factory->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnLoad,&decoder)) ||
       FAILED(decoder->GetFrame(0,&frame)) ||
       FAILED(factory->CreateBitmapScaler(&scaler)) ||
       FAILED(scaler->Initialize(frame.Get(),width,height,WICBitmapInterpolationModeFant)) ||
       FAILED(factory->CreateFormatConverter(&rgba)) ||
       FAILED(rgba->Initialize(scaler.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,
                               nullptr,0,WICBitmapPaletteTypeCustom)) ||
       FAILED(rgba->CopyPixels(nullptr,width*4,UINT(pixels.size()),pixels.data()))) return false;
    // Lift the charcoal letters against the dark toolbar, retaining the orange gradient.
    if(id==103) for(size_t i=0;i<pixels.size();i+=4) {
        if(pixels[i]<160) {
            pixels[i]=255; pixels[i+1]=239; pixels[i+2]=219;
        }
    }
    D3D11_TEXTURE2D_DESC desc={};
    desc.Width=width; desc.Height=height; desc.MipLevels=desc.ArraySize=1;
    desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM; desc.SampleDesc.Count=1;
    desc.Usage=D3D11_USAGE_IMMUTABLE; desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA data={pixels.data(),width*4,0};
    ComPtr<ID3D11Texture2D> texture;
    return SUCCEEDED(device->CreateTexture2D(&desc,&data,&texture)) &&
           SUCCEEDED(device->CreateShaderResourceView(texture.Get(),nullptr,view));
}

static bool loadBrand(ID3D11Device* device) {
    HRESULT init=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    if(FAILED(init) && init!=RPC_E_CHANGED_MODE) return false;
    ComPtr<IWICImagingFactory> factory;
    bool ok=SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,
                                       IID_PPV_ARGS(&factory))) &&
            brandTexture(device,factory.Get(),102,32,32,&kitten) &&
            brandTexture(device,factory.Get(),103,86,26,&lettering);
    factory.Reset();
    if(SUCCEEDED(init)) CoUninitialize();
    return ok;
}

static void wordmark() {
    ui::Dummy(V(133,ui::GetFrameHeight()));
    auto p=ui::GetItemRectMin();
    float y=p.y+float(int(ui::GetFrameHeight()/2));
    auto d=ui::GetWindowDrawList();
    if(kitten && lettering) {
        d->AddImage((ImTextureID)(uintptr_t)kitten.Get(),V(p.x+2,y-16),V(p.x+34,y+16));
        d->AddImage((ImTextureID)(uintptr_t)lettering.Get(),V(p.x+38,y-13),V(p.x+124,y+13));
    } else d->AddText(V(p.x+8,y-8),accent,"lazyTool");
}
