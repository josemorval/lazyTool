// Shared shader interface. Each project appends a function per operator.
struct SunData { float4 dir,axisX,axisY,tint,spot; };
cbuffer Frame:register(b0) {
    float4 eyeTime, rightAspect, upFocus, forwardLens, passData;
    float4 effects, grading, controls;
    float4 postSettings[8], sampleInfo, renderMode;
    SunData suns[2];
};
cbuffer Params:register(b1) { float4 args[GPU_SLOTS]; };
#define time eyeTime.w
#define PI 3.14159265359
struct Item { float3 pos; float size; float3 color; float angle; };
RWStructuredBuffer<Item> result:register(u0);
StructuredBuffer<Item> source:register(t4);
Texture2D image:register(t6);
Texture2D inputFrame:register(t7);
SamplerState linearClamp:register(s0);
Texture2D<float> sunShadow[2]:register(t11);
SamplerComparisonState sunCompare:register(s1);
// Shared by the depth pass and receivers. Retain homogeneous w for clipping
// triangles that cross the emitter plane. Infinite far plane, near = 0.1.
float4 spotClip(SunData s,float3 p) {
    float3 d=p-s.spot.xyz;
    float z=-dot(d,s.dir.xyz);
    return float4(float2(dot(d,s.axisX.xyz),dot(d,s.axisY.xyz))*s.spot.w,z-.1,z);
}
float3 lightVector(SunData s,float3 p,out float attenuation) {
    attenuation=1;
    if(s.spot.w<=0) return s.dir.xyz;
    float3 delta=s.spot.xyz-p;
    float r2=max(.0001,dot(delta,delta));
    float3 L=delta*rsqrt(r2);
    float outer=s.spot.w*rsqrt(1+s.spot.w*s.spot.w);
    attenuation=smoothstep(outer,lerp(outer,1,.32),dot(L,s.dir.xyz))/max(.01,r2);
    return L;
}
float3 sunProject(SunData s,float3 p) {
    if(s.spot.w>0) {
        float4 clipPos=spotClip(s,p);
        return clipPos.xyz*float3(.5,.5,1)/max(.0001,clipPos.w)-float3(0,0,.5);
    }
    return float3(dot(p,s.axisX.xyz),dot(p,s.axisY.xyz),-dot(p,s.dir.xyz)*.5)*s.axisX.w;
}
float3 directLighting(float3 p,float3 n) {
    float3 light=.14;
    [unroll] for(int j=0;j<2;j++) {
        SunData s=suns[j];
        float attenuation;
        float3 L=lightVector(s,p,attenuation);
        float diffuse=saturate(dot(n,L));
        float vis=1;
        [branch] if(s.dir.w>0 && s.axisY.w>0 && diffuse>0 && attenuation>0) {
            float3 q=sunProject(s,p);
            float2 uv=.5+q.xy*float2(1,-1);
            float edge=1-smoothstep(.47,.5,max(max(abs(q.x),abs(q.y)),abs(q.z)));
            float bias=(.24+(1-diffuse)*(1+s.tint.w)) / 1536;
            if(s.spot.w>0) {
                edge=step(-.5,q.z);
                // Project a texel footprint onto the receiver plane.
                float2 grad=float2(dot(n,s.axisX.xyz),dot(n,s.axisY.xyz));
                float slope=dot(abs(grad),float2(1,1))*dot(L,s.dir.xyz)/max(.04,diffuse);
                bias=(.26+min(12.0,slope)*(1+s.tint.w))*2*(.5-q.z)/(1536*s.spot.w);
            }
            float lit=0;
            [unroll] for(int y=-1;y<=1;y++) [unroll] for(int x=-1;x<=1;x++)
                lit+=sunShadow[j].SampleCmpLevelZero(sunCompare,uv+float2(x,y)*(s.tint.w/1536),.5+q.z-bias);
            vis=1-edge*s.axisY.w*(1-lit/9);
        }
        light+=s.tint.rgb*(s.dir.w*diffuse*vis*attenuation);
    }
    return light;
}
float hash(float x) { return frac(sin(x*13.171+7.13)*43758.54); }
float2 turn(float2 p,float a) { return float2(p.x*cos(a)-p.y*sin(a),p.x*sin(a)+p.y*cos(a)); }
float3 sphere(float2 uv) {
    float u=uv.x*2*PI,v=uv.y*PI;
    return float3(cos(u)*sin(v),cos(v),sin(u)*sin(v));
}
float3 torus(float2 uv,float radius) {
    float u=uv.x*2*PI,v=uv.y*2*PI;
    return float3(cos(u)*(1+radius*cos(v)),radius*sin(v),sin(u)*(1+radius*cos(v)));
}
float3 surfaceOp(int op,float2 uv,uint id);
Item computeOp(int op,Item item,uint id,uint count);
float3 materialOp(int op,float3 p,inout float3 n,float3 v,float2 uv,float3 color,uint id);
float3 screenOp(int op,float2 uv,float3 color);

#ifdef GPU_INDIRECT
RWByteAddressBuffer drawArgs:register(u2);
#endif
#ifdef GPU_DISPATCH
void dispatchOp(int op,uint id,uint count);
#endif
[numthreads(64,1,1)]
void generateCS(uint3 tid:SV_DispatchThreadID) {
    uint i=tid.x;
    if(i>=(uint)passData.y) return;
#ifdef GPU_DISPATCH
    if(passData.z==-1) {dispatchOp((int)passData.x,i,(uint)passData.y);return;}
#endif
#ifdef GPU_INDIRECT
    if(passData.z==2) {
        Item live=source[i];
        if(live.size>0) {
            uint dest;
            drawArgs.InterlockedAdd(4,1,dest);
            result[dest]=live;
        }
        return;
    }
#endif
    Item item;
    item.pos=0; item.size=1; item.color=1; item.angle=0;
    if(passData.z>0) item=source[i];
    result[i]=computeOp((int)passData.x,item,i,(uint)passData.y);
}
struct Vary {
    float4 clip:SV_Position;
    float3 world:TEXCOORD0;
    float3 normal:TEXCOORD1;
    float2 uv:TEXCOORD2;
    nointerpolation float3 tint:TEXCOORD3;
    nointerpolation uint id:TEXCOORD4;
    float z:TEXCOORD5;
};
#ifdef GPU_RIBBON
float3 curveOp(int op,Item item,float u,uint id,inout float width,inout float3 light);
float4 projectCurve(float3 world) {
    float3 d=world-eyeTime.xyz;
    float z=dot(d,forwardLens.xyz);
    return float4(float2(dot(d,rightAspect.xyz)/rightAspect.w,dot(d,upFocus.xyz))*forwardLens.w,(z-.04)*1.00035,z);
}
Vary stripVertex(Item item,uint vertex,uint id) {
    Vary o=(Vary)0;
    if(item.size<=0) { o.clip=float4(0,0,-1,1);return o; }
    float du=1/(-passData.z),u=(vertex/2)*du;
    float side=(vertex&1)?1:-1;
    float width=1,dummyWidth=1;
    float3 light=item.color,unused=0;
    float3 p=curveOp((int)passData.x,item,u,id,width,light);
    float h=(u>.999?-du:du);
    float3 q=curveOp((int)passData.x,item,u+h,id,dummyWidth,unused);
    float4 a=projectCurve(p),b=projectCurve(q);
    float2 tangent=(b.xy*a.w-a.xy*b.w)*float2(rightAspect.w,1)*sign(h);
    float2 normal=float2(-tangent.y,tangent.x)*rsqrt(max(1e-14,dot(tangent,tangent)));
    a.xy+=normal*side*(max(.01,width)+1.4)*a.w/float2(1280,720);
    a.xy+=sampleInfo.yz*a.w;
    o.clip=a;o.z=a.w;o.uv=float2(side,width);o.tint=light;
    return o;
}
#endif
Vary surfaceVS(uint vertex:SV_VertexID,uint id:SV_InstanceID) {
    Item item=source[id];
#ifdef GPU_RIBBON
    [branch] if(passData.z<0) return stripVertex(item,vertex,id);
#endif
    int op=(int)passData.x;
    float w=passData.z;
    if(w>64) {
        uint cell=vertex/6,j=vertex%6;
        uint corner=j<3?j:(j==3?0:j-2);
        vertex=(cell/(uint)w+(corner>=2))*((uint)w+1)+cell%(uint)w+(corner==1||corner==2);
    }
    float2 uv=float2(vertex%((uint)w+1),vertex/((uint)w+1))/w;
    float3 p=surfaceOp(op,uv,id);
#ifdef GPU_SCREEN_TARGET
    if(passData.y<0) {
        Vary quad;
        float2 center=item.pos.xy;
        float2 pointUV=center+turn(p.xy,item.angle)*item.size/float2(rightAspect.w,1);
        quad.clip=float4(pointUV*float2(2,-2)+float2(-1,1),0,1);
        quad.world=item.pos;quad.normal=float3(0,0,1);
        quad.tint=item.color;quad.uv=uv;quad.id=id;quad.z=0;
        return quad;
    }
#endif
    float3 du=surfaceOp(op,uv+float2(.0004,0),id)-p;
    float3 dv=surfaceOp(op,uv+float2(0,.0004),id)-p;
    float3 n=cross(du,dv);
    n=dot(n,n)>1e-18 ? normalize(n) : float3(0,1,0);
#ifdef BILLBOARD_MESH
    if(BILLBOARD_MESH(op)) {
        float2 local=turn(p.xy,item.angle);
        p=local.x*rightAspect.xyz+local.y*upFocus.xyz+p.z*forwardLens.xyz;
        n=-forwardLens.xyz;
    } else
#endif
    {
        p.xz=turn(p.xz,item.angle);
        n.xz=turn(n.xz,item.angle);
    }
    Vary o;
    o.world=p*item.size+item.pos;
    o.normal=n; o.uv=uv; o.id=id; o.tint=item.color;
    if(renderMode.y>0) {
        SunData light=suns[(int)renderMode.y-1];
        if(light.spot.w>0) o.clip=spotClip(light,o.world);
        else {
            float3 q=sunProject(light,o.world);
            o.clip=float4(q.xy*2,.5+q.z,1);
        }
        o.z=0;
        return o;
    }
    float3 d=o.world-eyeTime.xyz;
    o.z=dot(d,forwardLens.xyz);
    o.clip=float4(float2(dot(d,rightAspect.xyz)/rightAspect.w,dot(d,upFocus.xyz))*forwardLens.w,
                  (o.z-.04)*1.00035,o.z);
    o.clip.xy+=sampleInfo.yz*o.clip.w;
    return o;
}
// Only blended materials sample the frozen pre-particle scene. Its alpha holds
// linear eye depth, not coverage. The hardware depth test still hides occluded fragments.
static float particleOpacity = 1;
static float2 particleUV = 0;
static float particleGap = 60;
float softParticle(float distanceToFade) {
    return saturate(particleGap / max(0.0001, distanceToFade));
}
float3 particleBackground(float2 offsetUV) {
    return inputFrame.SampleLevel(linearClamp, particleUV + offsetUV, 0).rgb;
}
float4 surfacePS(Vary i):SV_Target {
#ifdef GPU_RIBBON
    if(passData.z<0) {
        float w=max(0,i.uv.y);
        float mask=saturate((1+w-abs(i.uv.x)*(w+1.4))*.5)*saturate(w);
        clip(mask-.002);
        return float4(max(0,i.tint)*mask,i.z);
    }
#endif
#ifdef GPU_SCREEN_TARGET
    if(passData.y<0) {
        float3 normal=i.normal;
        float3 data=materialOp((int)passData.w,i.world,normal,float3(0,0,1),i.uv,i.tint,i.id);
        return float4(data,particleOpacity);
    }
#endif
    float3 v=normalize(eyeTime.xyz-i.world), n=normalize(i.normal);
    if(FLAT_MESH((int)passData.x)) n=normalize(cross(ddx(i.world),ddy(i.world)));
    if(dot(n,v)<0) n=-n;
#ifdef PARTICLE_MATERIAL
    bool blended=PARTICLE_MATERIAL((int)passData.w);
#else
    bool blended=false;
#endif
    if(blended) {
        uint w,h;
        inputFrame.GetDimensions(w,h);
        particleUV=i.clip.xy/float2(w,h);
        particleGap=inputFrame.Load(int3(int2(i.clip.xy),0)).a-i.z;
    }
    float3 c=materialOp((int)passData.w,i.world,n,v,i.uv,i.tint,i.id);
    if(blended) return float4(clamp(c,0,50),saturate(particleOpacity));
    if(suns[0].dir.w>0) c*=directLighting(i.world,n);
    return float4(clamp(c,0,50),i.z);
}
float4 layerPS(float4 clip:SV_Position,float2 uv:TEXCOORD0):SV_Target {
    float4 s=float4(0,0,0,60);
    if(passData.z>0) s=inputFrame.SampleLevel(linearClamp,uv,0);
    return float4(clamp(screenOp((int)passData.x,uv,s.rgb),0,50),s.a);
}
