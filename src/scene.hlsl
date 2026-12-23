cbuffer Frame : register(b0)
{
    float4 eyeTime;
    float4 rightAspect;
    float4 upFocus;
    float4 forwardLens;
    float4 postParams;
    float4 effects, grading;
    float4 weather;
    float4 aperture, scatterFx, lensFx, curveFx, filmFx, finishFx, cinemaFx, fringeFx;
    float4 timing, quality;

};

Texture2D scene : register(t0);
Texture2D glow : register(t1);
SamplerState linearClamp : register(s0);


float rnd(float2 q) {
    float3 a=frac(q.xyx*float3(.1031,.103,.0973));
    a+=dot(a,a.yzx+33.33);
    return frac((a.x+a.y)*a.z);
}
struct Screen {
    float4 clip : SV_Position;
    float2 uv : TEXCOORD0;
};

Screen screenVS(uint id : SV_VertexID)
{
    Screen o;
    o.uv = float2((id << 1) & 2, id & 2);
    o.clip = float4(o.uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
    return o;
}

float luma(float3 c) { return dot(c,float3(.2126,.7152,.0722)); }
float circleOfConfusion(float z) {
    float limit=max(0,aperture.y);
    return clamp((z-upFocus.w)*postParams.z*aperture.x/max(z,.1),-limit,limit);
}

// Combine linear HDR before the optical passes. Preserve current depth at edges.
float4 resolvePS(Screen s):SV_Target {
    int3 p=int3(s.clip.xy,0);
    float4 c=scene.Load(p);
    c.rgb=lerp(glow.Load(p).rgb,c.rgb,timing.w);
    return c;
}
float iris(float2 d) {
    float2 a=abs(d);
    float support=max(a.y,dot(a,float2(.8660254,.5)));
    return lerp(1,.8660254/max(.0001,support),cinemaFx.z);
}
// Distance from the centre in aperture radii. Interpolate the boundary
// in the same direction as iris() so partial blade settings stay consistent.
float pupilDistance(float2 p) {
    float2 a=abs(p);
    float hex=max(a.y*1.15470054,a.x+a.y*.57735027);
    if(cinemaFx.z>=1) return hex;
    float circle=length(a);
    return circle*hex/max(.00001,lerp(hex,circle,cinemaFx.z));
}
struct DofGather {
    float3 farRGB,nearRGB;
    float farW,nearW,coverage,area;
};
void gatherDof(inout DofGather g,float4 tap,float z,float coc,float dist,float edge,float area) {
    float tc=circleOfConfusion(tap.a);
    float highlight=1+aperture.w*saturate(luma(tap.rgb)-1);
    float front=smoothstep(.02,.12,z-tap.a)*saturate(-tc);
    // Normalize the near layer by each source disc's area.
    float density=1/max(1,tc*tc);
    float mask=saturate((-tc-dist)/edge+.5)*front*area;
    g.nearRGB+=tap.rgb*mask*highlight*density;
    g.nearW+=mask*highlight*density;
    g.coverage+=mask;
    g.area+=area;
    float similar=1-smoothstep(.04,.18,abs(tap.a-z)/max(.2,z));
    float w=saturate((abs(coc)-dist)/edge+.75)*max(similar,step(0,coc)*step(z,tap.a));
    w*=highlight*(1-front)*area;
    g.farRGB+=tap.rgb*w;
    g.farW+=w;
}
// Signed defocus, with a separate foreground layer for silhouettes.
float4 dofPS(Screen s):SV_Target {
    float4 center=scene.Load(int3(s.clip.xy,0));
    float coc=circleOfConfusion(center.a),radius=abs(coc);
    float2 px=postParams.xy*float2(aperture.z,1);
    float3 base=center.rgb;
    float occlusion=0;
    float angle=quality.x<.5?rnd(s.clip.xy)*6.283:.392699;
    float2 d=float2(cos(angle),sin(angle));
    [unroll] for(int j=0;j<8;j++) {
        float z=scene.SampleLevel(linearClamp,s.uv+d*px*max(3,aperture.y*.48),0).a;
        radius=max(radius,-circleOfConfusion(z));
        // Probe thin silhouettes close to the center and at the pupil edge.
        if(quality.x>.5 && aperture.y>3) {
            float2 offset=d*px*aperture.y;
            float inner=scene.SampleLevel(linearClamp,s.uv+offset*.19,0).a;
            float outer=scene.SampleLevel(linearClamp,s.uv+offset*.84,0).a;
            radius=max(radius,-circleOfConfusion(min(inner,outer)));
        }
        float dz=center.a-z;
        occlusion+=smoothstep(.02,.1,dz)*(1-smoothstep(.22,.62,dz));
        d=mul(float2x2(.7071,-.7071,.7071,.7071),d);
    }
    [branch] if(radius>.55) {
        DofGather g=(DofGather)0;
        [branch] if(quality.x<.5) {
            g.farRGB=center.rgb;g.farW=1;
            [loop] for(int i=0;i<36;i++) {
                float dist=sqrt((i+.5)/36)*radius;
                float2 uv=s.uv+d*px*(dist*iris(d));
                gatherDof(g,scene.SampleLevel(linearClamp,uv,0),center.a,coc,dist,1,1);
                d=mul(float2x2(-.73737,-.67549,.67549,-.73737),d);
            }
        } else {
            // Cover the complete footprint, including subpixel lights. A sample at
            // the junction of four texels is their bilinear mean. Keep a single
            // texel footprint for narrow kernels and for the highest setting.
            float aspect=clamp(aperture.z,.4,2);
            float stride=(quality.x<1.5 && radius*min(1,aspect)>5)?2:1;
            float2 extent=ceil((radius+.5)*float2(aspect,1)/stride);
            float2 first=-extent*stride+(stride-1)*.5;
            [loop] for(float y=first.y;y<=-first.y;y+=stride) {
                [loop] for(float x=first.x;x<=-first.x;x+=stride) {
                    float dist=pupilDistance(float2(x/aspect,y));
                    float area=saturate((radius-dist)/stride+.5);
                    [branch] if(area>0) {
                        float4 tap=scene.SampleLevel(linearClamp,s.uv+float2(x,y)*postParams.xy,0);
                        gatherDof(g,tap,center.a,coc,dist,stride,area);
                    }
                }
            }
        }
        float3 farRGB=g.farW>.0001?g.farRGB/g.farW:center.rgb;
        base=lerp(farRGB,g.nearRGB/max(.0001,g.nearW),saturate(g.coverage*1.35/max(.001,g.area)));
    }
    base*=saturate(1-occlusion*finishFx.y*.25);
    return float4(base,center.a);
}

// Approximate one diffuse bounce from visible HDR surfaces in view space.
float3 viewPoint(float2 uv,float z) {
    return float3((2*uv-1)*float2(rightAspect.w,-1)/forwardLens.w,1)*z;
}
float3 adjacent(float2 uv,float2 stepUV,float3 p) {
    float2 a=uv+stepUV,b=uv-stepUV;
    float3 f=viewPoint(a,scene.SampleLevel(linearClamp,a,0).w)-p;
    float3 g=p-viewPoint(b,scene.SampleLevel(linearClamp,b,0).w);
    return abs(f.z)<abs(g.z)?f:g;
}
float4 bouncePS(Screen s):SV_Target {
    float2 centerUV=s.uv+.5*postParams.xy;
    float4 c=scene.Load(int3(s.clip.xy*2,0));
    if(c.a>=59.9 || c.a<.04) return float4(0,0,0,c.a);
    float3 p=viewPoint(centerUV,c.a);
    float3 dx=adjacent(centerUV,float2(postParams.x,0),p);
    float3 dy=adjacent(centerUV,float2(0,postParams.y),p);
    float3 n=cross(dx,dy);
    n*=rsqrt(max(1e-18,dot(n,n)));
    float reach=max(.05,quality.z);
    float scale=min(150,.5*forwardLens.w*reach/(c.a*postParams.y));
    float phase=frac(52.982*frac(dot(s.clip.xy,float2(.06711056,.00583715))));
    float2 axis=float2(cos(phase*6.283),sin(phase*6.283));
    float3 indirect=0;
    [loop] for(int j=0;j<40;j++) {
        float u=(j+phase)/40;
        float2 uv=centerUV+axis*postParams.xy*(2+scale*u*u);
        axis=mul(float2x2(-.73737,-.67549,.67549,-.73737),axis);
        if(any(uv<=0)||any(uv>=1)) continue;
        float4 tap=scene.SampleLevel(linearClamp,uv,0);
        float3 delta=viewPoint(uv,tap.a)-p;
        float dist=max(.001,length(delta));
        float w=saturate(dot(n,delta)/dist-.035)*saturate(1-dist/reach);
        float mid=scene.SampleLevel(linearClamp,(centerUV+uv)*.5,0).a;
        w*=smoothstep(-.1*reach,0,mid-(tap.a+c.a)*.5);
        float3 flux=min(tap.rgb,postParams.z);
        indirect+=max(0,lerp(luma(flux),flux,quality.w))*w;
    }
    return float4(indirect*(quality.y*5/40),c.a);
}
// Joint bilateral reconstruction keeps bounced light on its receiving surface.
float4 combineBouncePS(Screen s):SV_Target {
    float4 c=scene.Load(int3(s.clip.xy,0));
    if(c.a>=59.9 || c.a<.04) return c;
    float3 energy=0;
    float sum=0;
    int2 base=int2(s.clip.xy*.5);
    [unroll] for(int y=-2;y<=2;y++) [unroll] for(int x=-2;x<=2;x++) {
        int2 xy=base+int2(x,y);
        float4 tap=glow.Load(int3(xy,0));
        float2 delta=float2(xy)+.5-s.clip.xy*.5;
        float dz=(tap.w-c.a)/max(.018,c.a*.018);
        float w=exp2(-.35*dot(delta,delta)-dz*dz);
        energy+=tap.rgb*w;sum+=w;
    }
    c.rgb+=energy/max(.001,sum)*(.3+.7*saturate(c.rgb));
    return c;
}

float4 bloomPS(Screen s):SV_Target {
    float3 total=0;
    [unroll] for(int i=0;i<4;i++) {
        float2 delta=float2(i&1,i>>1)-.5;
        float3 v=scene.SampleLevel(linearClamp,s.uv+delta*postParams.xy,0).rgb;
        float y=max(max(v.r,v.b),v.g),k=max(.001,scatterFx.z);
        float soft=clamp(y-scatterFx.y+k,0,2*k);
        float energy=max(y-scatterFx.y,soft*soft/(4*k));
        total+=v*(energy/max(y,.00001));
    }
    return float4(total*.25,1);
}
float3 tent(Texture2D tex,float2 uv,float2 d) {
    float3 c=0;
    [unroll] for(int y=-1;y<=1;y++) [unroll] for(int x=-1;x<=1;x++)
        c+=tex.SampleLevel(linearClamp,uv+d*float2(x,y),0).rgb*((2-abs(x))*(2-abs(y)));
    return c/16;
}
float4 reducePS(Screen s):SV_Target {
    return float4(tent(scene,s.uv,postParams.xy),1);
}
float4 expandPS(Screen s):SV_Target {
    float3 local=tent(scene,s.uv,postParams.xy*.59);
    float3 diffuse=tent(glow,s.uv,postParams.xy);
    return float4(lerp(local,diffuse,saturate(scatterFx.w)),1);
}

Texture2D optics : register(t3);

// First-order double reflections between lens surfaces. Integrate the
// defocused pupil, with wavelength-dependent magnification and coating.
float3 ghost(float2 sensor,float magnification,float radius,float3 coating)
{
    float2 q=sensor/magnification;
    float2 disp=q*(.011+.026*dot(q,q));
    float2 extent=radius*float2(.42,1);
    // The second input is the filtered 1/8-scale HDR highlight buffer.
    // Tile the pupil at its texel pitch, with fractional edge coverage.
    float2 pitch=postParams.xy*2;
    float2 span=extent/pitch;
    float feather=1.25/min(span.x,span.y);
    float2 bound=ceil(span*(1+.5*feather));
    if(any(abs(q)> .5+abs(disp)+bound*pitch)) return 0;
    float3 total=0;
    float weight=0;
    [loop] for(float y=-bound.y;y<=bound.y;y++) {
        [loop] for(float x=-bound.x;x<=bound.x;x++) {
            float2 offset=float2(x,y);
            float r=pupilDistance(offset/span);
            float w=1-smoothstep(1-.5*feather,1+.5*feather,r);
            if(w>0) {
                float2 h=q+offset*pitch;
                float2 edge=abs(h);
                float mask=1-smoothstep(.46,.5,max(edge.x,edge.y));
                float3 src=float3(glow.SampleLevel(linearClamp,.5+h-disp,0).r,
                                  glow.SampleLevel(linearClamp,.5+h,0).g,
                                  glow.SampleLevel(linearClamp,.5+h+disp,0).b);
                total+=w*mask*src;
                weight+=w;
            }
        }
    }
    float cosI=rsqrt(1+dot(q,q)*4/(forwardLens.w*forwardLens.w));
    float F=.04+.96*pow(1-cosI,5);
    return total*coating*(F*F*72/(max(weight,.001)*magnification*magnification));
}

// Three diffraction axes of a six-blade pupil, measured in sensor pixels.
float3 diffraction(float2 uv) {
    float3 rays=0;
    float2 axis=float2(.984808,.173648);
    [unroll] for(int blade=0;blade<3;blade++) {
        // Integrate the original falloff in equal sub-texel steps so the
        // narrowest highlights remain connected even at the tips.
        [loop] for(int j=0;j<48;j++) {
            float u0=sqrt(j/48.0),u1=sqrt((j+1)/48.0);
            float u=(u0+u1)*.5;
            float2 d=axis*postParams.xy*(.5+31*(j+.5)/48);
            float3 a=scene.SampleLevel(linearClamp,uv+d,0).rgb;
            float3 b=scene.SampleLevel(linearClamp,uv-d,0).rgb;
            float3 energy=a+b;
            rays+=min(energy,16)*lerp(float3(1,.76,.53),float3(.37,.68,1),u)*(1-u)*(u1-u0)*1.8;
        }
        axis=mul(float2x2(.5,-.8660254,.8660254,.5),axis);
    }
    return rays;
}
// Convolve all visible HDR highlights with a horizontal line spread function.
float4 lensPS(Screen s):SV_Target
{
    float3 sum=0;
    [loop] for(int i=0;i<320;i++) {
        float2 st=float2((i+.5)*postParams.x,s.uv.y);
        float d=abs(st.x-s.uv.x);
        float3 rgb=scene.SampleLevel(linearClamp,st,0).rgb;
        float brightness=dot(rgb,float3(.21,.72,.07));
        rgb*=.16+.84*smoothstep(1.6,7,brightness);
        float3 tail=exp(-d*float3(6,4.2,2.8));
        sum+=rgb*tail*(.018+.037*exp(-d*22));
    }
    float2 q=s.uv-.5;
    float3 internal=ghost(q,-.39,.043,float3(.46,.83,1))
                   +ghost(q,-.83,.083,float3(1,.36,.15))
                   +ghost(q,.62,.028,float3(.59,.22,1))
                   +ghost(q,-1.37,.056,float3(.14,.86,.54));
    float3 light=lensFx.x*sum*float3(.09,.46,1)+lensFx.y*internal;
    float3 stars=0;
    [branch] if(cinemaFx.w>0) stars=cinemaFx.w*diffraction(s.uv);
    return float4(grading.w==9?stars:lensFx.z*light+stars,1);
}

Texture2D original:register(t9);
Texture2D bright:register(t10);

float3 tone(float3 c) {
    c=max(0,c)*grading.x;

    float contrast=max(.01,curveFx.y);
    c=.18*pow(max(0,c/.18),contrast);
    c=max(0,c+finishFx.z);
    float shoulder=max(.05,curveFx.w);
    if(curveFx.x<.5) {
        // Log exposure with a smooth toe and a luminance-preserving shoulder.
        float lum=max(.00001,luma(c));
        float middle=clamp(curveFx.z,.02,.8);
        float slope=lerp(1.22,1.22/sqrt(shoulder),smoothstep(.18,1,lum));
        float mapped=1/(1+(1/middle-1)*pow(.18/lum,slope));
        float3 rgb=c*(mapped/lum);
        float peak=max(rgb.r,max(rgb.g,rgb.b));
        float highlight=smoothstep(.52,1,mapped);
        float fit=(1-mapped)/max(.0001,peak-mapped);
        return lerp(mapped,rgb,min(1,fit)*(1-highlight*.45*shoulder));
    }
    c*=max(.02,curveFx.z)/.18;
    if(curveFx.x<1.5) return (c*(2.51*c+.03))/(c*(2.43*c+.59*shoulder)+.14);
    return 1-exp(-c*1.23/shoulder);
}

// Keep these IDs aligned with GpuKind in gpu_types.h.
static const int PostBloom=29, PostLens=30, PostTone=31, PostFilm=32,
                 PostFinish=33, PostFringe=35, PostDisplay=37;
float4 finishPS(Screen s):SV_Target {
    float2 q=s.uv-.5;
    int stage=(int)postParams.w;
    float2 d=postParams.xy;
    float4 center=scene.Load(int3(s.clip.xy,0));
    float3 color=center.rgb;
    // Radial separation scales with render size. Keep the optical axis fixed.
    [branch] if(stage==PostFringe && lensFx.w>0) {
        float2 radial=s.uv-fringeFx.yz;
        float radius=length(radial);
        float2 delta=radial/max(radius,.00001)*(.005*lensFx.w)
                     *pow(saturate(radius*1.414214),fringeFx.x);
        float3 red=scene.SampleLevel(linearClamp,s.uv+delta,0).rgb;
        float3 blue=scene.SampleLevel(linearClamp,s.uv-delta,0).rgb;
        color=float3(red.r,center.g,blue.b);
        // Overlapping spectral bands have unit gain on neutral surfaces.
        [branch] if(fringeFx.w>0) {
            float3 warm=scene.SampleLevel(linearClamp,s.uv+delta*.5,0).rgb;
            float3 cool=scene.SampleLevel(linearClamp,s.uv-delta*.5,0).rgb;
            float3 bands=float3((red.r+warm.r)*.5,
                (warm.g+2*center.g+cool.g)*.25,(blue.b+cool.b)*.5);
            color=lerp(color,bands,fringeFx.w);
        }
    }
    int diagnostic=(int)grading.w;
    if(stage==PostFringe && diagnostic==10) color=saturate(4*abs(color-center.rgb));
    if(stage==PostFinish) {
        color+=clamp(color-tent(scene,s.uv,d),-.065,.065)*finishFx.x;
        if(abs(q.y)>finishFx.w) color=0;
    }
    if(stage==PostBloom) {
        float3 bloom=glow.SampleLevel(linearClamp,s.uv,0).rgb;
        color+=effects.y*scatterFx.x*bloom;
        if(diagnostic==2) color=bloom;
        if(diagnostic==7) color=bright.SampleLevel(linearClamp,s.uv,0).rgb;
    }
    if(stage==PostLens) {
        float2 spread=float2(0,d.y*5);
        float3 flare=optics.SampleLevel(linearClamp,s.uv,0).rgb*.72
            +(optics.SampleLevel(linearClamp,s.uv-spread,0).rgb+optics.SampleLevel(linearClamp,s.uv+spread,0).rgb)*.14;
        color+=effects.z*flare;
        if(diagnostic==3 || diagnostic==9) color=flare;
    }
    if(stage==PostTone) color=tone(color);
    if(stage==PostFilm) {
        color*=float3(1+filmFx.y,1,1-filmFx.y);
        color=max(0,lerp(luma(color),color,filmFx.x))*saturate(1-4*filmFx.z*dot(q,q));
        color+=(rnd(s.clip.xy+frac(eyeTime.w*19.7)*65)-.5)*filmFx.w;
    }
    if(stage!=PostDisplay) return float4(color,center.a);
    if(diagnostic==4) return float4(saturate(center.aaa/14),1);
    if(diagnostic==5) {
        float c=circleOfConfusion(center.a)/max(.1,aperture.y);
        return float4(saturate(float3(-c,1-abs(c)*5,c)),1);
    }
    if(diagnostic==10) return float4(color,1);
    color=pow(saturate(color),1/2.2);
    float endTime=timing.x>0?timing.x:27.35;
    float fade=smoothstep(0,.65,eyeTime.w)*(1-smoothstep(endTime-1.35,endTime-.35,eyeTime.w));
    return float4(saturate(color)*fade,1);
}
// End composite
