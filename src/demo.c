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
#define GRID 12
#define CAPACITY (GRID*GRID*GRID+3)
#define SIDES 32
#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

typedef struct { float x, y, z; } Vec;
typedef struct { Vec p, n; } Vertex;
typedef struct { Vec p; float material; Vec axis; float w; } Instance;
typedef struct { float x, y, z, w; } Four;
typedef struct { Four dir, right, up, tint; } Sun;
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
typedef struct {
    Vec start, direction;
    float release; int across, down, run;
} Tile;

#include "scene.inc"

static const float pitch = 0.275f;
static const float floorY = -1.65f;
static ID3D11Device *device;
static ID3D11DeviceContext *ctx;
static IDXGISwapChain *swap;
enum { Layers=5 };
static Target output, scene, down[Layers], bloomUp[Layers-1], focused, mirror, shadow, optics;
static ID3D11DepthStencilView *depth;
static ID3D11VertexShader *meshVS, *screenVS;
static ID3D11PixelShader *meshPS, *bloomPS, *reducePS, *expandPS, *dofPS, *resolvePS, *bouncePS, *combineBouncePS, *lensPS, *finishPS;
static ID3D11InputLayout *layout;
static ID3D11Buffer *cube, *cave, *instances, *constants;
static Frame frame;
static void setFx(const float *values)
{
    int i;
    for(i=0;i<FX_COUNT;i++) frame.fx[i]=values[i];
}
static Tile tiles[GRID * GRID * GRID + 1];
static int tileCount, caveCount;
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

static float smooth(float a, float b, float x)
{
    float t = clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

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

static float noise(unsigned int x)
{
    x = (x ^ (x >> 16)) * 0x7feb352du;
    x = (x ^ (x >> 15)) * 0x846ca68bu;
    return (float)((x ^ (x >> 16)) & 65535u) / 65535.0f;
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

static int vertexShaders(void)
{
    static const D3D11_INPUT_ELEMENT_DESC elements[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"NORMAL",   0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"INSTANCE", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 0, D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"INSTANCE", 1, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 16, D3D11_INPUT_PER_INSTANCE_DATA, 1}
    };
    ID3DBlob *code = compile("meshVS", "vs_5_0");
    const void *data;
    SIZE_T size;
    int ok;
    if (!code) return 0;
    data = ID3D10Blob_GetBufferPointer(code);
    size = ID3D10Blob_GetBufferSize(code);
    ok = SUCCEEDED(ID3D11Device_CreateVertexShader(device, data, size, 0, &meshVS)) &&
         SUCCEEDED(ID3D11Device_CreateInputLayout(device, elements, ARRAY_COUNT(elements), data, size, &layout));
    ID3D10Blob_Release(code);
    if (!ok) return 0;
    code = compile("screenVS", "vs_5_0");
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
    return unpack(packedShaders,sizeof(packedShaders),shaders,sizeof(shaders)) && target(&shadow, WIDTH, HEIGHT) && target(&optics,WIDTH/4,HEIGHT/4) && target(&mirror, WIDTH, HEIGHT) && target(&scene, WIDTH, HEIGHT) && target(&focused, WIDTH, HEIGHT) && vertexShaders() &&
           pixelShader("meshPS", &meshPS) && pixelShader("bloomPS", &bloomPS) &&
           pixelShader("reducePS",&reducePS) && pixelShader("expandPS",&expandPS) && pixelShader("dofPS",&dofPS) && pixelShader("resolvePS",&resolvePS) && pixelShader("bouncePS",&bouncePS) && pixelShader("combineBouncePS",&combineBouncePS) && pixelShader("lensPS",&lensPS) && pixelShader("finishPS", &finishPS);
}

static const int quad[6] = {0, 1, 2, 0, 2, 3};
enum { cubeCount = 6 * 3 * 3 * 6 };

static Vertex bevel(Vec point)
{
    const float h = 0.262f;
    Vec core = vec(clamp(point.x, -h, h), clamp(point.y, -h, h), clamp(point.z, -h, h));
    Vertex v;
    v.n = unit(sub(point, core));
    v.p = add(core, scale(v.n, 0.013f));
    return v;
}

static ID3D11Buffer *makeCube(void)
{
    static Vertex mesh[cubeCount];
    static const float edge[] = {-0.275f, -0.262f, 0.262f, 0.275f};
    Vertex *dst = mesh;
    int face, x, y, j;
    for (face = 0; face < 6; ++face) {
        for (y = 0; y < 3; ++y) {
            for (x = 0; x < 3; ++x) {
                for (j = 0; j < 6; ++j) {
                    float a = edge[x + (quad[j] == 1 || quad[j] == 2)];
                    float b = edge[y + (quad[j] >= 2)];
                    float h = (face & 1) ? -edge[3] : edge[3];
                    Vec p = vec(h, a, b);
                    if (face / 2 == 1) p = vec(b, h, a);
                    if (face / 2 == 2) p = vec(a, b, h);
                    *dst++ = bevel(p);
                }
            }
        }
    }
    return buffer(sizeof(mesh), D3D11_BIND_VERTEX_BUFFER, mesh);
}

static Vertex *triangle(Vertex *out, Vec a, Vec b, Vec c, Vec inward)
{
    Vec n = unit(cross(sub(b, a), sub(c, a)));
    if (dot(n, inward) < 0.0f) n = scale(n, -1.0f);
    out[0].p = a;
    out[1].p = b;
    out[2].p = c;
    out[0].n = out[1].n = out[2].n = n;
    return out + 3;
}

static ID3D11Buffer *makeCave(void)
{
    static const float heights[] = {-1.65f,-1.65f,-1.65f,-1.65f,-0.5f,2,4,6,8,9};
    static const float radii[] = {0.015f,4,12,20,21,21,16,10,6,0.04f};
    static Vec rings[ARRAY_COUNT(radii)][SIDES];
    static Vertex mesh[(ARRAY_COUNT(radii) - 1) * SIDES * 6 + SIDES * 6];
    Vertex *dst = mesh;
    unsigned int j, k;
    for (j = 0; j < ARRAY_COUNT(radii); ++j) {
        for (k = 0; k < SIDES; ++k) {
            float angle = 6.2831853f * ((float)k + 0.42f * (float)(j & 1)) / SIDES;
            float lump = sine(angle * 3.0f + (float)j * 0.53f) * 0.095f;
            float radius = radii[j] * (1.0f + lump + 0.19f * (noise(j * 61 + k) - 0.5f));
            float roughness = j < 3 ? 0.24f : 0.96f;
            float height = heights[j] + minf(radius * 0.12f, roughness) * (noise(j * 37 + k) - 0.5f);
            rings[j][k] = vec(radius * cosine(angle), j < 4 ? floorY : height, radius * sine(angle));
        }
    }
    for (j = 0; j < ARRAY_COUNT(radii) - 1; ++j) {
        for (k = 0; k < SIDES; ++k) {
            unsigned int next = (k + 1) % SIDES;
            Vec a = rings[j][k], b = rings[j][next];
            Vec c = rings[j + 1][next], d = rings[j + 1][k];
            Vec inward = sub(vec(0.0f, 1.1f, 0.0f), scale(add(add(a, b), add(c, d)), 0.25f));
            dst = triangle(dst, a, b, c, inward);
            dst = triangle(dst, a, c, d, inward);
        }
    }
    for (k = 0; k < SIDES; ++k) {
        unsigned int next = (k + 1) % SIDES;
        dst = triangle(dst, vec(0, heights[0], 0), rings[0][k], rings[0][next], vec(0, 1, 0));
        j = ARRAY_COUNT(radii) - 1;
        dst = triangle(dst, vec(0, heights[j], 0), rings[j][k], rings[j][next], vec(0, -1, 0));
    }
    caveCount = (int)(dst - mesh);
    return buffer(caveCount * sizeof(Vertex), D3D11_BIND_VERTEX_BUFFER, mesh);
}

static void makeTiles(void)
{
    int x, y, z;
    Tile *lead = tiles;
    lead->start = vec(-0.5f*pitch, floorY+8.5f*pitch, -5.5f*pitch);
    lead->direction = vec(1,0,0);
    lead->release = 1.05f;
    lead->across = 6;
    lead->down = 8;
    lead->run = 48;
    tileCount = 1;
    for (z=0; z<GRID; ++z) for (x=0; x<GRID; ++x) {
        float ridge = 2.0f + sine(x*.74f+z*.37f) + .84f*cosine(z*.91f-x*.42f);
        int height = 8 + (int)clamp(ridge+2*noise(13*z+x+987)-.6f,0,4);
        if (!z && x>=5) height=8;
        for (y=height-1; y>=0; --y) {
            Tile *a = &tiles[tileCount++];
            int k = x<6 ? x : 11-x;
            a->direction = vec(x<6 ? -1.f : 1.f,0,0);
            a->start = vec((x-5.5f)*pitch, floorY+(y+0.5f)*pitch,(z-5.5f)*pitch);
            if(y>=8) {
                // Remove the weathered crown from above, in a wave towards the back.
                a->down = -1;
                a->release = .42f + .14f*z + .06f*(x<5?5-x:x-5)
                           + .68f*(11-y) + .18f*noise(x+13*z+47);
            } else {
                a->across = k;
                a->down = y;
                a->run = 6*y+5-k;
                a->release = 4.65f + .14f*z + (x<6 ? .24f : 0) + ((7-y)*15.8f+1.75f*k)/6.65f;
            }
        }
    }
}

static Instance place(Vec p, float material)
{
    Instance i;
    i.p = p;
    i.material = material;
    i.axis = vec(0, 0, 0);
    i.w = 1.0f;
    return i;
}

static Instance moveTile(const Tile *tile, float time)
{
    const float q = 1.570796327f;
    Vec up = vec(0,1,0), d = tile->direction, axis = cross(up,d);
    Instance i = place(tile->start, 1);
    float age = maxf(0,time-tile->release);
    float step = tile==tiles ? 2.75f*minf(age,2.18f)+6.65f*maxf(0,age-2.18f) : 6.65f*age;
    int top = tile->across, wall = tile->down;
    float angle = 0;
    // The lip uses two quarter turns about the same fixed edge.
    int n;
    for (n=0; n<top+wall+tile->run+(wall>0) && step>0; ++n) {
        int lip = n==top && wall>0;
        int vertical = n>top && n<top+wall;
        float duration = lip ? 2.0f : 1.0f;
        float f = minf(1,step/duration);
        float a = q*duration*mix(f,smooth(0,1,f),0.66f);
        Vec normal = vertical ? d : up;
        Vec travel = vertical ? scale(up,-1) : d;
        float c = cosine(a), sn = sine(a);
        i.p = add(i.p,scale(add(scale(travel,1-c+sn),scale(normal,c+sn-1)),pitch*0.5f));
        angle += a;
        step -= duration;

    }
    i.axis = scale(axis, sine(angle * 0.5f));
    i.w = cosine(angle * 0.5f);
    return i;
}

// Locked compositions. The action crosses the focus plane.
static void camera(float t)
{
    Vec eye, look;
    float lens;
    if(t<1.64f) {
        eye=vec(.36f,.87f,-2.14f);
        look=vec(-.014f,.71f,-1.51f);
        lens=2.24f;
    } else if(t<3.36f) {
        eye=vec(2.82f,2.52f,-4.85f);
        look=vec(.12f,.75f,-.27f);
        lens=2.68f;
    } else if(t<4.99f) {
        eye=vec(3.75f,-.27f,-3.48f);
        look=vec(1.73f,-.47f,-1.34f);
        lens=1.55f;
    } else if(t<7.74f) {
        eye=vec(4.87f,-1.47f,-4.42f);
        look=vec(4.72f,-1.51f,-1.37f);
        lens=1.39f;
    } else if(t<15.5f) {
        eye=vec(4.64f,2.42f,-7.22f);
        look=vec(0,-.52f,0);
        lens=1.62f;
    } else if(t<20) {
        eye=vec(5.58f,-1.16f,-2.86f);
        look=vec(3.58f,-1.49f,-.8f);
        lens=2.28f;
    } else {
        eye=vec(1.2f,6.15f,-6.6f);
        look=vec(0,-1.33f,0);
        lens=.59f;
    }
    Vec forward = unit(sub(look, eye));
    Vec right = unit(cross(vec(0, 1, 0), forward));
    Vec up = cross(forward, right);
    frame.eye = four(eye, t);
    frame.right = four(right, (float)WIDTH / HEIGHT);
    frame.up = four(up, dot(sub(look, eye), forward));
    frame.forward = four(forward, lens);
}

static void viewport(UINT w, UINT h)
{
    D3D11_VIEWPORT vp;
    vp.TopLeftX = vp.TopLeftY = vp.MinDepth = 0.0f;
    vp.Width = (float)w;
    vp.Height = (float)h;
    vp.MaxDepth = 1.0f;
    ID3D11DeviceContext_RSSetViewports(ctx, 1, &vp);
}

static void drawMesh(ID3D11Buffer *mesh, UINT count, UINT copies, UINT start)
{
    ID3D11Buffer *buffers[] = {mesh, instances};
    static const UINT strides[] = {sizeof(Vertex), sizeof(Instance)};
    static const UINT offsets[] = {0, 0};
    ID3D11DeviceContext_IASetVertexBuffers(ctx, 0, 2, buffers, strides, offsets);
    ID3D11DeviceContext_DrawInstanced(ctx, count, copies, 0, start);
}

// Each active emitter produces a 4x4x4 group of small cube instances.
static ID3D11ComputeShader *scatter;
static ID3D11Buffer *emitters, *chips, *chipMesh;
static ID3D11ShaderResourceView *sources;
static ID3D11UnorderedAccessView *particles;

static int makeParticles(void)
{
    D3D11_SHADER_RESOURCE_VIEW_DESC inDesc = {0};
    D3D11_UNORDERED_ACCESS_VIEW_DESC outDesc = {0};
    static Vertex mesh[36];
    ID3DBlob *code = compile("scatterCS","cs_5_0");
    HRESULT hr;
    int j;
    if(!code) return 0;
    hr = ID3D11Device_CreateComputeShader(device, ID3D10Blob_GetBufferPointer(code),
                                         ID3D10Blob_GetBufferSize(code),0,&scatter);
    ID3D10Blob_Release(code);
    if(FAILED(hr)) return 0;
    for(j=0;j<36;j++) {
        int face=j/6, k=quad[j%6];
        float a=k==1||k==2 ? .275f : -.275f, b=k>=2 ? .275f : -.275f;
        float h=face&1 ? -.275f : .275f;
        mesh[j].p=face<2 ? vec(h,a,b) : face<4 ? vec(b,h,a) : vec(a,b,h);
        mesh[j].n=face<2 ? vec(h,0,0) : face<4 ? vec(0,h,0) : vec(0,0,h);
    }
    chipMesh=buffer(sizeof(mesh),D3D11_BIND_VERTEX_BUFFER,mesh);
    emitters=buffer(CAPACITY*sizeof(Four),D3D11_BIND_SHADER_RESOURCE,0);
    chips=buffer(CAPACITY*64*sizeof(Instance),D3D11_BIND_VERTEX_BUFFER|D3D11_BIND_UNORDERED_ACCESS,0);
    inDesc.Format=outDesc.Format=DXGI_FORMAT_R32G32B32A32_FLOAT;
    inDesc.ViewDimension=D3D11_SRV_DIMENSION_BUFFER;
    inDesc.Buffer.NumElements=CAPACITY;
    outDesc.ViewDimension=D3D11_UAV_DIMENSION_BUFFER;
    outDesc.Buffer.NumElements=CAPACITY*128;
    return chipMesh && emitters && chips &&
        SUCCEEDED(ID3D11Device_CreateShaderResourceView(device,(ID3D11Resource*)emitters,&inDesc,&sources)) &&
        SUCCEEDED(ID3D11Device_CreateUnorderedAccessView(device,(ID3D11Resource*)chips,&outDesc,&particles));
}

static void scatterChips(Four *list, int count)
{
    ID3D11UnorderedAccessView *none=0;
    if(!count) return;
    ID3D11DeviceContext_UpdateSubresource(ctx,(ID3D11Resource*)emitters,0,0,list,0,0);
    ID3D11DeviceContext_CSSetShader(ctx,scatter,0,0);
    ID3D11DeviceContext_CSSetShaderResources(ctx,0,1,&sources);
    ID3D11DeviceContext_CSSetUnorderedAccessViews(ctx,0,1,&particles,0);
    ID3D11DeviceContext_Dispatch(ctx,count,1,1);
    ID3D11DeviceContext_CSSetUnorderedAccessViews(ctx,0,1,&none,0);
}

static void drawTiles(int solid,int groups)
{
    drawMesh(cube,cubeCount,solid,1);
    if(groups) {
        ID3D11Buffer *buffers[]={chipMesh,chips};
        static const UINT strides[]={sizeof(Vertex),sizeof(Instance)}, offsets[]={0,0};
        ID3D11DeviceContext_IASetVertexBuffers(ctx,0,2,buffers,strides,offsets);
        ID3D11DeviceContext_DrawInstanced(ctx,36,64*groups,0,0);
    }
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
static int caveSolid,caveGroups;
static int drawCave(float t,int autoCamera)
{
    static int loaded;
    static Instance data[GRID * GRID * GRID + 3];
    static const float clear[] = {0.029f, 0.043f, 0.055f, 65.0f};
    static Four active[CAPACITY];
    int j,solid=0,groups=0;
    if(!loaded) {
        cube=makeCube();cave=makeCave();makeTiles();
        instances=buffer(CAPACITY*sizeof(Instance),D3D11_BIND_VERTEX_BUFFER,0);
        if(!cube || !cave || !instances || !makeParticles()) return 0;
        loaded=1;
    }
    data[0] = place(vec(0,0,0),0);
    for(j=0;j<tileCount;j++) {
        Tile *a=&tiles[j];
        float age=t-a->release;
        if(age>=0 && age<2.2f) {
            Vec origin=a->start;
            if(a->down>=0) origin.y+=pitch*.5f;
            active[groups++]=four(origin,a->down<0 ? age : age+4);
        }
        if(a->down<0 && age>=.72f) continue;
        data[++solid]=moveTile(a,t);
        data[solid].material+=noise(j+153)*.1f;
        if(a->down<0) {
            data[solid].w=data[solid].material;
            data[solid].material=2+clamp(age/.72f,0,1);
        }
    }
    scatterChips(active,groups);
    data[1].material = 1.25f;
    if(autoCamera) {
        camera(t);
        frame.forward.w *= frame.grading.y;
        frame.up.w *= frame.grading.z;
    }
    ID3D11DeviceContext_UpdateSubresource(ctx, (ID3D11Resource *)instances, 0, 0, data, 0, 0);
    viewport(WIDTH, HEIGHT);
    ID3D11DeviceContext_IASetInputLayout(ctx, layout);
    ID3D11DeviceContext_VSSetShader(ctx, meshVS, 0, 0);
    ID3D11DeviceContext_PSSetShader(ctx, meshPS, 0, 0);
    {
        ID3D11ShaderResourceView *empty = 0;
        ID3D11DeviceContext_PSSetShaderResources(ctx, 2, 1, &empty);
        frame.pass = four(vec(0,0,0),2);
        ID3D11DeviceContext_UpdateSubresource(ctx, (ID3D11Resource *)constants, 0, 0, &frame, 0, 0);
        ID3D11DeviceContext_OMSetRenderTargets(ctx, 1, &shadow.rt, depth);
        ID3D11DeviceContext_ClearRenderTargetView(ctx, shadow.rt, clear);
        ID3D11DeviceContext_ClearDepthStencilView(ctx, depth, D3D11_CLEAR_DEPTH, 1, 0);
        drawTiles(solid,groups);
    }
    frame.pass = four(vec(1.0f/WIDTH,1.0f/HEIGHT,0),1);
    ID3D11DeviceContext_UpdateSubresource(ctx, (ID3D11Resource *)constants, 0, 0, &frame, 0, 0);
    ID3D11DeviceContext_OMSetRenderTargets(ctx, 1, &mirror.rt, depth);
    ID3D11DeviceContext_PSSetShaderResources(ctx, 2, 1, &shadow.srv);
    ID3D11DeviceContext_ClearRenderTargetView(ctx, mirror.rt, clear);
    ID3D11DeviceContext_ClearDepthStencilView(ctx, depth, D3D11_CLEAR_DEPTH, 1, 0);
    drawTiles(solid,groups);
    frame.pass.w = 0;
    ID3D11DeviceContext_UpdateSubresource(ctx, (ID3D11Resource *)constants, 0, 0, &frame, 0, 0);
    ID3D11DeviceContext_OMSetRenderTargets(ctx, 1, &scene.rt, depth);
    ID3D11DeviceContext_PSSetShaderResources(ctx, 0, 1, &mirror.srv);
    ID3D11DeviceContext_ClearRenderTargetView(ctx, scene.rt, clear);
    ID3D11DeviceContext_ClearDepthStencilView(ctx, depth, D3D11_CLEAR_DEPTH, 1.0f, 0);
    drawTiles(solid,groups);
    drawMesh(cave, caveCount, 1, 0);
    caveSolid=solid;caveGroups=groups;
    return 1;
}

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
