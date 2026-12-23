#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <compressapi.h>

#include "fx.h"
#ifndef WIDTH
#define WIDTH 1280
#define HEIGHT 720
#endif
#ifndef PLAYER_FULL
#define PLAYER_FULL 0
#define PLAYER_KEYS 1
#endif
#ifndef PLAYER_END
#define PLAYER_END 0
#endif
typedef struct { float x, y, z; } Vec;
typedef struct { float x, y, z, w; } Four;
typedef struct { Four dir, right, up, tint, spot; } Sun;
typedef struct { Four eye, right, up, forward, pass;
    Four effects, grading;
    Four weather;
    float fx[FX_COUNT];
    Four timing,quality;
    Sun sun[2];
} Frame;
typedef struct {
    ID3D11RenderTargetView *rt;
    ID3D11ShaderResourceView *srv;
} Target;

#include "scene.inc"

static ID3D11Device *device;
static ID3D11DeviceContext *ctx;
static IDXGISwapChain *swap;
enum { Layers=5 };
static Target output, scene, down[Layers], bloomUp[Layers-1], focused, mirror, optics;
static ID3D11DepthStencilView *depth;
static ID3D11VertexShader *screenVS;
static ID3D11PixelShader *bloomPS, *reducePS, *expandPS, *dofPS, *resolvePS, *bouncePS, *combineBouncePS, *lensPS, *finishPS;
static ID3D11Buffer *constants;
static Frame frame;
static void setFx(const float *values)
{
    int i;
    for(i=0;i<FX_COUNT;i++) frame.fx[i]=values[i];
}
static HWND window;
#ifndef STRATA_EDITOR
static int paused, restart;
int _fltused;
#endif

static float sine(float v)
{
    __asm {
        fld v
        fsin
        fstp v
    }
    return v;
}

static float cosine(float v)
{
    return sine(v + 1.570796327f);
}

static float root(float v)
{
    __asm {
        fld v
        fsqrt
        fstp v
    }
    return v;
}

static float minf(float a, float b) { return a < b ? a : b; }
static float maxf(float a, float b) { return a > b ? a : b; }
static float clamp(float x, float a, float b) { return minf(maxf(x, a), b); }
static float mix(float a, float b, float t) { return a + (b - a) * t; }

static Vec vec(float x, float y, float z)
{
    Vec v;
    v.x = x;
    v.y = y;
    v.z = z;
    return v;
}

static Vec add(Vec a, Vec b) { return vec(a.x + b.x, a.y + b.y, a.z + b.z); }
static Vec sub(Vec a, Vec b) { return vec(a.x - b.x, a.y - b.y, a.z - b.z); }
static Vec scale(Vec a, float f) { return vec(a.x * f, a.y * f, a.z * f); }

static float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static Vec cross(Vec a, Vec b)
{
    return vec(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}

static Vec unit(Vec v) { return scale(v, 1.0f / root(dot(v, v))); }

static Four four(Vec v, float w)
{
    Four r;
    r.x = v.x;
    r.y = v.y;
    r.z = v.z;
    r.w = w;
    return r;
}

static ID3D11Buffer *buffer(UINT size, UINT bind, const void *data)
{
    D3D11_BUFFER_DESC desc;
    D3D11_SUBRESOURCE_DATA init;
    ID3D11Buffer *result = 0;
    ZeroMemory(&desc, sizeof(desc));
    ZeroMemory(&init, sizeof(init));
    desc.ByteWidth = size;
    desc.BindFlags = bind;
    desc.Usage = D3D11_USAGE_DEFAULT;
    init.pSysMem = data;
    ID3D11Device_CreateBuffer(device, &desc, data ? &init : 0, &result);
    return result;
}

static int target(Target *t, UINT w, UINT h)
{
    D3D11_TEXTURE2D_DESC d;
    ID3D11Texture2D *texture = 0;
    int ok;
    ZeroMemory(&d, sizeof(d));
    d.Width = w;
    d.Height = h;
    d.ArraySize = d.MipLevels = d.SampleDesc.Count = 1;
    d.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
    d.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(ID3D11Device_CreateTexture2D(device, &d, 0, &texture))) return 0;
    ok = SUCCEEDED(ID3D11Device_CreateRenderTargetView(device, (ID3D11Resource *)texture, 0, &t->rt)) &&
         SUCCEEDED(ID3D11Device_CreateShaderResourceView(device, (ID3D11Resource *)texture, 0, &t->srv));
    ID3D11Texture2D_Release(texture);
    return ok;
}

static ID3DBlob *compile(const char *entryPoint, const char *profile)
{
    ID3DBlob *code = 0, *errors = 0;
    if (FAILED(D3DCompile(shaders, sizeof(shaders), "scene.hlsl", 0, 0,
                         entryPoint, profile, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &errors))) {
        if (errors) MessageBoxA(window, (const char *)ID3D10Blob_GetBufferPointer(errors), entryPoint, MB_ICONERROR);
    }
    if (errors) ID3D10Blob_Release(errors);
    return code;
}

static int pixelShader(const char *name, ID3D11PixelShader **shader)
{
    ID3DBlob *code = compile(name, "ps_5_0");
    HRESULT hr;
    if (!code) return 0;
    hr = ID3D11Device_CreatePixelShader(device, ID3D10Blob_GetBufferPointer(code),
                                       ID3D10Blob_GetBufferSize(code), 0, shader);
    ID3D10Blob_Release(code);
    return SUCCEEDED(hr);
}

static int screenShader(void)
{
    int ok;
    ID3DBlob *code = compile("screenVS", "vs_5_0");
    if (!code) return 0;
    ok = SUCCEEDED(ID3D11Device_CreateVertexShader(device, ID3D10Blob_GetBufferPointer(code),
                                                  ID3D10Blob_GetBufferSize(code), 0, &screenVS));
    ID3D10Blob_Release(code);
    return ok;
}

static int unpack(const void *src,SIZE_T length,void *dst,SIZE_T capacity)
{
    DECOMPRESSOR_HANDLE decoder;
    SIZE_T bytes;
    int ok;
    if (!CreateDecompressor(COMPRESS_ALGORITHM_MSZIP, 0, &decoder)) return 0;
    ok = Decompress(decoder, (void*)src, length, dst, capacity, &bytes) &&
         bytes == capacity;
    CloseDecompressor(decoder);
    return ok;
}

static int graphics(void)
{
    DXGI_SWAP_CHAIN_DESC sd;
    D3D11_TEXTURE2D_DESC td;
    D3D11_RASTERIZER_DESC rd;
    D3D11_SAMPLER_DESC ss;
    ID3D11Texture2D *texture = 0;
    ID3D11RasterizerState *raster = 0;
    ID3D11SamplerState *sampler = 0;
    HRESULT hr;
    ZeroMemory(&sd, sizeof(sd));
    sd.BufferDesc.Width = WIDTH;
    sd.BufferDesc.Height = HEIGHT;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.SampleDesc.Count = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.BufferCount = 1;
    sd.OutputWindow = window;
    sd.Windowed = TRUE;
    if (FAILED(D3D11CreateDeviceAndSwapChain(0, D3D_DRIVER_TYPE_HARDWARE, 0, 0, 0, 0,
                                           D3D11_SDK_VERSION, &sd, &swap, &device, 0, &ctx)))
        return 0;
    if (FAILED(IDXGISwapChain_GetBuffer(swap, 0, &IID_ID3D11Texture2D, (void **)&texture))) return 0;
    hr = ID3D11Device_CreateRenderTargetView(device, (ID3D11Resource *)texture, 0, &output.rt);
    ID3D11Texture2D_Release(texture);
    if (FAILED(hr)) return 0;
    ZeroMemory(&td, sizeof(td));
    td.Width = WIDTH;
    td.Height = HEIGHT;
    td.ArraySize = td.MipLevels = td.SampleDesc.Count = 1;
    td.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    td.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    if (FAILED(ID3D11Device_CreateTexture2D(device, &td, 0, &texture))) return 0;
    hr = ID3D11Device_CreateDepthStencilView(device, (ID3D11Resource *)texture, 0, &depth);
    ID3D11Texture2D_Release(texture);
    if (FAILED(hr)) return 0;
    ZeroMemory(&rd, sizeof(rd));
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_NONE;
    rd.DepthClipEnable = TRUE;
    if (FAILED(ID3D11Device_CreateRasterizerState(device, &rd, &raster))) return 0;
    ID3D11DeviceContext_RSSetState(ctx, raster);
    ID3D11RasterizerState_Release(raster);
    ZeroMemory(&ss, sizeof(ss));
    ss.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
    ss.AddressU = ss.AddressV = ss.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    ss.ComparisonFunc = D3D11_COMPARISON_NEVER;
    ss.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(ID3D11Device_CreateSamplerState(device, &ss, &sampler))) return 0;
    ID3D11DeviceContext_PSSetSamplers(ctx, 0, 1, &sampler);
    ID3D11DeviceContext_CSSetSamplers(ctx,0,1,&sampler);
    ID3D11DeviceContext_VSSetSamplers(ctx,0,1,&sampler);
    ID3D11SamplerState_Release(sampler);
    constants = buffer(sizeof(Frame), D3D11_BIND_CONSTANT_BUFFER, 0);
    if (!constants) return 0;
    ID3D11DeviceContext_VSSetConstantBuffers(ctx, 0, 1, &constants);
    ID3D11DeviceContext_PSSetConstantBuffers(ctx, 0, 1, &constants);
    ID3D11DeviceContext_IASetPrimitiveTopology(ctx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    {
        static const float defaults[FX_COUNT]=FX_DEFAULTS;
        int i;
        setFx(defaults);
        for(i=0;i<Layers;i++) {
            if(!target(&down[i],WIDTH>>(i+1),HEIGHT>>(i+1))) return 0;
            if(i<Layers-1 && !target(&bloomUp[i],WIDTH>>(i+1),HEIGHT>>(i+1))) return 0;
        }
    }
    return unpack(packedShaders,sizeof(packedShaders),shaders,sizeof(shaders)) && target(&optics,WIDTH/4,HEIGHT/4) && target(&mirror, WIDTH, HEIGHT) && target(&scene, WIDTH, HEIGHT) && target(&focused, WIDTH, HEIGHT) && screenShader() &&
           pixelShader("bloomPS", &bloomPS) &&
           pixelShader("reducePS",&reducePS) && pixelShader("expandPS",&expandPS) && pixelShader("dofPS",&dofPS) && pixelShader("resolvePS",&resolvePS) && pixelShader("bouncePS",&bouncePS) && pixelShader("combineBouncePS",&combineBouncePS) && pixelShader("lensPS",&lensPS) && pixelShader("finishPS", &finishPS);
}

static const int quad[6] = {0, 1, 2, 0, 2, 3};
static void viewport(UINT w, UINT h)
{
    D3D11_VIEWPORT vp;
    vp.TopLeftX = vp.TopLeftY = vp.MinDepth = 0.0f;
    vp.Width = (float)w;
    vp.Height = (float)h;
    vp.MaxDepth = 1.0f;
    ID3D11DeviceContext_RSSetViewports(ctx, 1, &vp);
}

static void post(Target *to, Target *from, ID3D11ShaderResourceView *second,
                 ID3D11PixelShader *shader, float dx, float dy)
{
    ID3D11ShaderResourceView *inputs[] = {from->srv, second};
    ID3D11ShaderResourceView *none[] = {0, 0};
    frame.pass.x = dx;
    frame.pass.y = dy;
    ID3D11DeviceContext_UpdateSubresource(ctx, (ID3D11Resource *)constants, 0, 0, &frame, 0, 0);
    ID3D11DeviceContext_OMSetRenderTargets(ctx, 1, &to->rt, 0);
    ID3D11DeviceContext_PSSetShaderResources(ctx, 0, 2, inputs);
    ID3D11DeviceContext_PSSetShader(ctx, shader, 0, 0);
    ID3D11DeviceContext_Draw(ctx, 3, 0);
    ID3D11DeviceContext_PSSetShaderResources(ctx, 0, 2, none);
}

#if defined(STRATA_EDITOR) || PLAYER_KEYS
#include "editor/wire.h"
#endif
#include "gpu_runtime.h"
#ifndef STRATA_EDITOR
#include "project.inc"
#if PLAYER_KEYS
#include "player_hud.h"
#endif

static LRESULT CALLBACK windowProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l)
{
    if (msg == WM_DESTROY) PostQuitMessage(0);
    if (msg == WM_KEYDOWN && !(l & (1L << 30))) {
        if (w == VK_ESCAPE) DestroyWindow(hwnd);
        if (PLAYER_KEYS && w == VK_SPACE) paused = !paused;
        if (PLAYER_KEYS && w == 'R') restart = 1;
#if PLAYER_KEYS
        if (w >= '1' && w <= '5') viewIndex = (int)w - '1';
        if (w == 'F') showStats = !showStats;
        if (w == 'H' || w == VK_F1) showHelp = !showHelp;
#endif
        return 0;
    }
    return DefWindowProcA(hwnd, msg, w, l);
}

void __cdecl entry(void)
{
    HINSTANCE app = GetModuleHandleA(0);
    WNDCLASSA wc;
    RECT rect;
    MSG msg;
    LARGE_INTEGER frequency, previous, now;
    float time = 0.0f, residual = 0.0f;
    int finished = 0;
    const DWORD style = PLAYER_FULL ? WS_POPUP : WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    ZeroMemory(&wc, sizeof(wc));
    wc.lpfnWndProc = windowProc;
    wc.hInstance = app;
    wc.lpszClassName = "Strata";
    wc.hCursor = LoadCursorA(0, IDC_ARROW);
    SetRect(&rect, 0, 0, WIDTH, HEIGHT);
    AdjustWindowRect(&rect, style, FALSE);
    RegisterClassA(&wc);
    window = CreateWindowExA(0, wc.lpszClassName, wc.lpszClassName, style,
                            PLAYER_FULL ? 0 : CW_USEDEFAULT, PLAYER_FULL ? 0 : CW_USEDEFAULT,
                            PLAYER_FULL ? GetSystemMetrics(SM_CXSCREEN) : rect.right - rect.left,
                            PLAYER_FULL ? GetSystemMetrics(SM_CYSCREEN) : rect.bottom - rect.top, 0, 0, app, 0);
    if (!window || !graphics()) goto error;
    { int n; for(n=0;packedOps[n].slot>=0;n++) gpuOps[packedOps[n].slot]=packedOps[n].op; }
    if(!unpack(packedGpu,sizeof(packedGpu),gpuSource,sizeof(gpuSource)) ||
       !initGraph() || graphShaders((const char*)gpuSource,sizeof(gpuSource),0,
#ifdef GPU_SIMULATION
        GPU_SIMULATION
#else
        0
#endif
    ,PROJECT_SECONDS)) goto error;
#if PLAYER_KEYS
    if(!initWire()) goto error;
#endif
    frame.timing.x=PROJECT_SECONDS;
    ShowWindow(window, SW_SHOW);
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&previous);
    for (;;) {
        while (PeekMessageA(&msg, 0, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) ExitProcess(0);
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
        QueryPerformanceCounter(&now);
        {
            float elapsed = (float)(now.LowPart - previous.LowPart) / (float)frequency.LowPart;
            previous = now;
            if (IsIconic(window)) { Sleep(30); continue; }
            if (!paused && !finished) {
                // Carry rounding error into the next frame on long timelines.
                float delta = elapsed + residual;
                float next = time + delta;
                residual = delta - (next - time);
                time = next;
            }
            if (time >= PROJECT_SECONDS) {
#if !PLAYER_KEYS && PLAYER_END == 1
                ExitProcess(0);
#elif !PLAYER_KEYS && PLAYER_END == 2
                static const float black[4]={0,0,0,1};
                finished=1;
                ID3D11DeviceContext_ClearRenderTargetView(ctx,output.rt,black);
                if (FAILED(IDXGISwapChain_Present(swap,1,0))) goto error;
                MsgWaitForMultipleObjects(0,0,FALSE,150,QS_ALLINPUT);
                continue;
#else
                time=residual=0;
#endif
            }
        }
        if (restart) {
            time = residual = 0.0f;
            restart = 0;
        }
        applyProject(time);
#if PLAYER_KEYS
        frame.grading.w=(float)viewPass[viewIndex];
        wireOpacity=viewIndex==4?.78f:0;
#endif
#ifdef GPU_SIMULATION
        if (FAILED(renderGraph(time,gpuOps,forces))) goto error;
#else
        if (FAILED(renderGraph(time,gpuOps,0))) goto error;
#endif
#if PLAYER_KEYS
        drawHud(time);
#endif
        {
            HRESULT shown=IDXGISwapChain_Present(swap,1,0);
            if(FAILED(shown)) goto error;
#if PLAYER_KEYS
            if(shown==S_OK) countFrame(frequency.LowPart);
#endif
        }
    }
error:
    MessageBoxA(window, "Unable to initialize or render the Direct3D 11 demo.", "lazyTool", MB_ICONERROR);
    ExitProcess(1);
}
#endif
