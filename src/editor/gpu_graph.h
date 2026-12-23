#pragma once
#include "project.h"
#include <sstream>
extern "C" const char* setGpuShaders(const char*,unsigned,int,int,float);
inline std::string gpuError;
inline std::string installed;
inline GpuOp live[GSize]{};
inline bool gpuReady=false;
inline unsigned monitorGeneration=0;
inline constexpr const char* gpuNames[]={"Empty","Surface","Instances","Transform","Material","Draw","Background","Texture","Filter","Camera","Load buffer","Simulation","Shared HLSL","Ribbon","Store","Recall","Dispatch","Feedback","Particles","Canvas","Snapshot","Indirect","Event","Call","","Directional","Bounce GI","Volumetric light","Depth of field","Bloom","Lens optics","Tone mapping","Film & color","Finishing","Shutter & iris","Chromatic fringe","Scene Color","Display","Frame","Spotlight"};
inline const char* defaults[]={
    "",
    "return sphere(uv);",
    "float a = 2 * PI * id / count + time * .23;\n"
    "item.pos = float3(cos(a), .25 * sin(a * 3 + time), sin(a)) * k.x;\n"
    "item.size = k.y;\n"
    "item.color = lerp(float3(.08, .38, .7), float3(1, .32, .06), hash(id));",
    "item.pos.y += k.x * sin(time * 2 + id * .43);",
    "float3 L = normalize(float3(-.5, .8, -.4));\n"
    "float spec = pow(saturate(dot(reflect(-L, n), v)), 55);\n"
    "return color * (.08 + saturate(dot(n, L))) + spec * 3 +\n"
    "       float3(.2, .6, 1) * pow(1 - saturate(dot(n, v)), 4);",
    "",
    "return lerp(float3(.09, .15, .23), float3(.005, .009, .021), uv.y);",
    "return .5 + .5 * cos(uv.x * 38 + uv.y * 13 + time + float3(0, 2, 4));",
    "float2 q = uv - .5;\n"
    "return color * saturate(1 - k.x * dot(q, q));",
    "","","// PBD kernel","// Shared functions",
    "float a = u * 2 * PI + item.angle;\n"
    "light = item.color * (1 - u);\n"
    "width = k.x;\n"
    "return item.pos + float3(cos(a), sin(a), u) * item.size;",
    "","",
    "// @params Radius\n"
    "Item a;\n"
    "a.pos = sphere(float2(hash(id), acos(2 * hash(id + 31) - 1) / PI)) * k.x;\n"
    "a.color = 1;\n"
    "a.size = .028;\n"
    "a.angle = 0;\n"
    "result[id] = a;",
    "// @params Speed\n"
    "if (reset) {\n"
    "    item.pos = sphere(float2(hash(id), hash(id + 8)));\n"
    "    item.size = .025;\n"
    "}\n"
    "item.pos.xz = turn(item.pos.xz, dt *k.x);",
    "// @params Speed|Size|Spread|Light\n"
    "if (reset || item.pos.y > 1.5) {\n"
    "    item.pos =\n"
    "        float3(hash(id) - .5, reset ? 3 * hash(id + 5) - 1.5 : -1.5, hash(id + 1) - .5) *\n"
    "        float3(k.z, 1, k.z);\n"
    "    item.angle = hash(id + 7) * 6.28;\n"
    "}\n"
    "item.pos += dt * float3(.2 * sin(time + item.angle), k.x * (.6 + hash(id + 9)),\n"
    "                        .08 * cos(time + item.angle));\n"
    "item.size = k.y * saturate(1 - abs(item.pos.y) / 1.5);\n"
    "item.color = k.w * float3(1, .38, .09);",
    "return float3(uv, .5 + .5 * sin(time));","","","","","","","","// Volumetric light","","","","","","","","","","","",""
};
static_assert(sizeof(defaults)/sizeof(defaults[0])==GEnd);
inline std::string shaderDefault(int kind) {
    if(kind>=FxFocus) return {};
    if(kind!=Pbd && kind!=Volume) return defaults[kind];
    std::ifstream in(kind==Volume?"src/volume.hlsl":"src/pbd.hlsl");
    return std::string(std::istreambuf_iterator<char>(in),{});
}
inline bool hasPbd(const GpuOp* ops) {
    for(int i=0;i<GSize;i++) if(ops[i].kind==Pbd) return true;
    return false;
}
inline int simulationCount(const std::string& code) {
    std::istringstream lines(code);
    std::string line;
    while(std::getline(lines,line)) {
        std::istringstream tokens(line);
        std::string directive,name;
        int count=0;
        if(tokens>>directive>>name>>count && directive=="#define" && name=="BALLS") return count;
    }
    return 0;
}
inline int solverSize(const GpuOp* ops) {
    for(int i=0;i<GGrid;i++) if(ops[i].kind==Pbd) return ops[i].count;
    return 0;
}
inline void createOp(Project& p,int slot,int kind) {
    auto& a=p.gpu[slot];
    p.resource[slot]={};
    p.stage[slot].clear();
    if(kind==Store || kind==Recall || kind==Canvas || kind==Snapshot)
        snprintf(p.resource[slot].data(),32,"r%d",slot);
    
    if(kind==EventDef || kind==EventCall) {
        snprintf(p.resource[slot].data(),32,"event%d",slot);
        if(kind==EventCall) for(int j=0;j<GGrid;j++) if(p.gpu[j].kind==EventDef) {
            p.resource[slot]=p.resource[j];break;
        }
    }
    a={kind,0,{1,0,0,0}};
    if(kind==EventCall) for(int j=0;j<GGrid;j++) if(p.gpu[j].kind==EventDef &&
        p.resource[j]==p.resource[slot]) {
        int effect=p.gpu[j].count;
        if(effect==FxBloom || effect==FxLens) {p.setupPost(slot,effect);a.kind=EventCall;}
        if(effect==BounceGI) a={EventCall,0,{1.25f,2,1,2}};
        break;
    }
    if(kind==Dispatch || kind==Feedback) a.count=256;
    if(kind==Particles) a={Particles,4096,{.6f,.012f,5,2}};
    if(kind==Canvas || kind==Texture) a.count=512;
    if(kind==Volume) a={Volume,32,{.045f,26,.54f,.18f}};
    if(kind==Surface) a.count=32;
    if(kind==Ribbon) a.count=96;
    if(kind==Generate) a={Generate,24,{2,.21f,0,0}};
    if(kind==Directional) a={Directional,16,{-53,32,2.4f,1},{1,.74f,.46f,1}};
    if(kind==BounceGI) a={BounceGI,0,{1.25f,2,1,2}};
    if(kind==Camera) a={Camera,0,{6,0,1.5f,2},{},SmoothKey};
    if(kind==Pbd) a={Pbd,0,{1,1,1,1}};
    if(kind==Spotlight) a={Spotlight,60,{-3,6,-3,100},{0,0,0,1}};
    if(kind>=FxFocus && kind<=LayoutFrame) p.setupPost(slot,kind);
    p.source[slot]=shaderDefault(kind);p.muted[slot]=false;
}
inline Project newGraph() {
    Project p=Project::initial();
    for(int port=7;port<11;port++) {
        int i=(port/3)*9+port%3;
        p.grid[i]={Value};p.grid[i+6]={Output,port};
    }
    createOp(p,0,Surface); createOp(p,GCols,Generate); createOp(p,2*GCols,Material); createOp(p,3*GCols,Draw);
    createOp(p,2,Backdrop); createOp(p,GGrid,Camera);p.addPost();
    return p;
}
inline std::string cellName(int i) {
    if(i>=GGrid) return "K"+std::to_string(i-GGrid+1);
    return std::string(1,char('A'+i%GCols))+std::to_string(i/GCols+1);
}

#include "pass_source.h"
// Check typed dependencies before dispatch. Invalid edits leave the last valid graph intact.
inline bool generateFlat(const Project& p,std::string& code,GpuOp* ops) {
    int displays=0,shutters=0;
    int suns=0,bounces=0,textures=0,backgrounds=0,simulations=0,ribbons=0;
    int available[GCols]={},buffers=0,images=0,feedback=0;
    bool indirect=false,dispatch=false;
    std::string saved[GResources],maps[GImages];
    int sizes[GResources]={};
    for(int i=0;i<GSize;i++) ops[i]=p.muted[i]?GpuOp{}:p.gpu[i];
    for(int c=0;c<GCols;c++) {
        int mesh=0,items=0;
        bool postChain=false;
        for(int i=c;i<GGrid;i+=GCols) {
            auto fail=[i](const char* reason){gpuError=cellName(i)+" / "+reason;return false;};
            auto& op=ops[i];
            if(op.kind>=FxFocus && op.kind<=FxFringe) {
                if(op.aim[1]<0 || op.aim[1]>5 || op.aim[2]<0 || op.aim[2]>10)
                    return fail("Invalid parameter binding.");
                if(op.kind==FxFocus && (op.count<0 || op.count>2)) return fail("Invalid DOF quality.");
                for(int lane=0;lane<4;lane++) {
                    int field=4*(op.kind-FxFocus)+lane;
                    op.arg[lane]=std::clamp(op.arg[lane],fxLo[field],fxHi[field]);
                }
            }
            if(op.kind==FxScene) postChain=true;
            if(op.kind>=FxFocus && op.kind<=FxOutput && !postChain)
                return fail("Start this column with Scene Color above the effect.");
            if(op.kind==FxOutput) {
                if(++displays>1) return fail("Use one Display. End other branches with Snapshot.");
                postChain=false;
            }
            if(op.kind==FxShutter && ++shutters>1) return fail("Shutter is shared across the scene. Use one.");
            std::string name=p.resource[i].data();
            if(op.kind==Store || op.kind==Recall || op.kind==Canvas || op.kind==Snapshot || (op.kind==Draw && !name.empty())) {
                if(name.empty() || name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_0123456789")!=std::string::npos)
                    return fail("Use a resource name with letters, digits or underscores.");
            }
            // Analytic emitters derive age from absolute time. Lower them to the
            // stateless compute path so scrubbing, paused edits and shutter samples
            // all see the same particles, with no persistent feedback allocation.
            if(op.kind==Particles && p.source[i].starts_with("// @analytic"))
                op.kind=Generate;
            if(op.kind==Store || op.kind==Modify) op.count=items;
            switch(op.kind) {
            case Store:
                if(!items) return fail("Store needs an instance buffer.");
                if(buffers==GResources) return fail("Maximum 8 stored buffers.");
                for(int j=0;j<buffers;j++) if(saved[j]==name) return fail("Duplicate buffer name.");
                op.aim[0]=float(buffers);saved[buffers]=name;sizes[buffers++]=items;break;
            case Recall: {
                int j=0;while(j<buffers && saved[j]!=name) ++j;
                if(j==buffers) return fail("Store this buffer earlier in the graph.");
                op.aim[0]=float(j);items=sizes[j];break;
            }
            case Canvas: case Snapshot:
                if(images==GImages) return fail("All 104 texture slots are occupied.");
                for(int j=0;j<images;j++) if(maps[j]==name) return fail("Duplicate texture name.");
                if(op.kind==Canvas && (op.count<1 || op.count>TexLimit)) return fail("Canvas resolution must be 1 to 16384.");
                op.aim[0]=float(images);maps[images++]=name;break;
            case Feedback: case Particles:
                if(feedback==GResources) return fail("Maximum 8 persistent simulations.");
                op.aim[0]=float(feedback++);
                [[fallthrough]];
            case Dispatch:
                dispatch|=op.kind==Dispatch;
                [[fallthrough]];
            case Generate:
                if(op.count<1 || op.count>GMax) return fail("Choose 1 to 4194240 instances.");
                items=op.count;break;
            case Pbd:
                op.count=simulationCount(p.source[i]);
                if(op.count<1 || op.count>MaxBodies) return fail("Define BALLS as an integer from 1 to 1024.");
                if(++simulations>1) return fail("Only one Simulation history per project.");
                for(float a:op.arg) if(a<0 || a>4) return fail("Simulation multipliers must be between 0 and 4.");
                break;
            case Material:
                if(op.count<BlendOpaque || op.count>=BlendCount) return fail("Invalid material blend mode.");
                break;
            case Surface:
                if(op.count<3 || op.count>MeshLimit) return fail("Surface resolution must be 3 to 26754.");
                mesh=op.count;break;
            case LoadBuffer:
                if(op.count<0 || op.count>=c || !available[op.count]) return fail("Select a populated column to the left.");
                items=available[op.count];break;
            case Modify:
                op.aim[1]=op.aim[2]=op.aim[3]=0;
                if(!items) return fail("Transform needs Instances or Load above it.");
                break;
            case Ribbon:
                if(!items) return fail("Ribbon needs an instance buffer above it.");
                if(op.count<4 || op.count>SegmentLimit) return fail("Choose 4 to 16777216 ribbon segments.");
                ribbons++;break;
            case Indirect: indirect=true; [[fallthrough]];
            case Draw:
                // A named Draw writes a full-resolution additive screen-space texture.
                if(op.kind==Draw) {
                    op.ease=0;
                    if(!name.empty()) {
                        if(images==GImages) return fail("Texture limit reached.");
                        for(int j=0;j<images;j++) if(maps[j]==name) return fail("Duplicate texture name.");
                        maps[images++]=name;
                        op.ease=images;
                    }
                }
                if(!mesh || !items) return fail("Draw needs a Surface and an instance buffer above it.");
                if(op.kind==Indirect) op.count=items;
                break;
            case Spotlight: case Directional:
                if(++suns>2) return fail("Use up to two lights across Directional and Spotlight.");
                if(op.kind==Spotlight) {
                    float d2=0;
                    for(int j=0;j<3;j++) {float d=op.arg[j]-op.aim[j];d2+=d*d;}
                    if(d2<.0001f) return fail("Move the spotlight away from its target.");
                    if(op.count<5 || op.count>150 || op.arg[3]<0 || op.arg[3]>5000 ||
                       op.aim[3]<0 || op.aim[3]>1) return fail("Invalid spotlight settings.");
                    break;
                }
                if(op.count<1 || op.count>200) return fail("Shadow width must be 1 to 200.");
                if(op.arg[2]<0 || op.arg[2]>10 || op.arg[3]<0 || op.arg[3]>1 ||
                   op.aim[3]<0 || op.aim[3]>3) return fail("Invalid directional light.");
                for(int j=0;j<3;j++) if(op.aim[j]<0 || op.aim[j]>1) return fail("Invalid light color.");
                break;
            case BounceGI:
                if(++bounces>1) return fail("Use one Bounce GI pass.");
                if(op.arg[0]<0 || op.arg[0]>5 || op.arg[1]<.05f || op.arg[1]>12 ||
                   op.arg[2]<0 || op.arg[2]>2 || op.arg[3]<.1f || op.arg[3]>8)
                    return fail("Invalid Bounce GI settings.");
                break;
            case Volume:
                if(op.count<1 || op.count>512) return fail("Use 1 to 512 volume samples.");
                break;
            case Texture:
                if(++textures>1) return fail("Use Canvas for additional named textures.");
                if(!op.count) op.count=512;
                if(op.count<1 || op.count>TexLimit) return fail("Texture resolution must be 1 to 16384.");
                break;
            case Backdrop: if(++backgrounds>1) return fail("Keep only one background.");break;
            }
        }
        available[c]=items;
    }
    // A view-independent generator may reuse its stream within ONE shutter sample.
    // Other writers in the column would overwrite it between shadow and main passes.
    for(int c=0;c<GCols;c++) {
        int writers=0,source=-1;
        for(int i=c;i<GGrid;i+=GCols) {
            auto& op=ops[i];
            if(op.kind==Generate || op.kind==Modify || op.kind==Feedback || op.kind==Particles || op.kind==Dispatch) ++writers;
            if(op.kind==Generate && p.source[i].find("// @reuseView")!=std::string::npos) source=i;
        }
        if(writers==1 && source>=0) ops[source].ease=1;
    }
    // Resolve named post textures once, before either preview or packing.
    std::vector<int> roots;
    int owner[GGrid],display=-1;
    for(int c=0;c<GCols;c++) {
        int root=-1;
        for(int i=c;i<GGrid;i+=GCols) {
            if(ops[i].kind==FxScene) {root=i;roots.push_back(i);ops[i].count=0;}
            owner[i]=root;
            if(ops[i].kind==FxOutput) {display=root;root=-1;}
        }
    }
    for(int rank=1;rank<=int(roots.size());rank++) {
        int chosen=-1;
        for(int root:roots) {
            if(ops[root].count || (root==display && rank<int(roots.size()))) continue;
            bool ready=true;
            for(int i=root;i<GGrid && owner[i]==root;i+=GCols) if(ops[i].kind==Filter) {
                for(int s=0;s<GGrid;s++) if(ops[s].kind==Snapshot && owner[s]>=0) {
                    std::string token="tex_"+std::string(p.resource[s].data());
                    size_t pos=p.source[i].find(token);
                    if(pos==std::string::npos) continue;
                    char after=p.source[i][pos+token.size()];
                    if(isalnum((unsigned char)after) || after=='_') continue;
                    if(owner[s]==root ? s>=i : !ops[owner[s]].count) ready=false;
                }
            }
            if(ready) {chosen=root;break;}
        }
        if(chosen<0) {gpuError="Post texture cycle or read before Snapshot. Keep Display on the final branch.";return false;}
        ops[chosen].count=rank;
    }
    for(int i=GGrid;i<GSize;i++) if(ops[i].kind==Camera) {
        auto& op=ops[i];
        if(op.arg[0]<.1f || op.arg[3]<.1f || op.count<0 || op.count>=p.lengthMs) {
            gpuError=cellName(i)+" / Invalid camera radius, lens or start.";return false;
        }
        for(int j=GGrid;j<i;j++) if(ops[j].kind==Camera && op.count==ops[j].count) {
            gpuError=cellName(i)+" / Duplicate cut time.";return false;
        }
    }
    std::ifstream base("src/gpu.hlsl");
    if(!base) {gpuError="Missing src/gpu.hlsl";return false;}
    std::ostringstream s;
    s<<"#define GPU_SLOTS "<<GSize<<"\n";
    s<<"#define FLAT_MESH(slot) (false";
    for(int i=0;i<GGrid;i++) if(ops[i].kind==Surface && p.source[i].starts_with("// @flat"))
        s<<" || ((slot)=="<<i<<")";
    s<<")\n";
    if(indirect) s<<"#define GPU_INDIRECT 1\n";
    if(dispatch) s<<"#define GPU_DISPATCH 1\n";
    if(ribbons) s<<"#define GPU_RIBBON 1\n";
    // A billboard uses local XY as its image plane and item.angle as in-plane rotation.
    s<<"#define BILLBOARD_MESH(slot) (false";
    for(int i=0;i<GGrid;i++) if(ops[i].kind==Surface && p.source[i].starts_with("// @billboard"))
        s<<" || ((slot)=="<<i<<")";
    s<<")\n";
    s<<"#define PARTICLE_MATERIAL(slot) (false";
    for(int i=0;i<GGrid;i++) if(ops[i].kind==Material && ops[i].count!=BlendOpaque)
        s<<" || ((slot)=="<<i<<")";
    s<<")\n";
    for(int i=0;i<GGrid;i++) if(ops[i].kind==Draw && ops[i].ease) {
        s<<"#define GPU_SCREEN_TARGET 1\n";break;
    }
    s<<base.rdbuf()<<'\n';
    for(int i=0;i<buffers;i++) s<<"StructuredBuffer<Item> buf_"<<saved[i]<<":register(t"<<16+i<<");\n";
    for(int i=0;i<images;i++) s<<"Texture2D tex_"<<maps[i]<<":register(t"<<24+i<<");\n";
    for(int kind:{(int)SharedCode,(int)Pbd}) for(int i=0;i<GSize;i++) if(ops[i].kind==kind) {
        if(kind==Pbd) s<<"#define pbdParams args["<<i<<"]\n";
        s<<"#line 1 \""<<cellName(i)<<"\"\n"<<p.source[i]<<"\n#line 1 \"GPU grid\"\n";
    }
    if(dispatch) {
        s<<"void dispatchOp(int op,uint id,uint count){\n";
        for(int i=0;i<GGrid;i++) if(ops[i].kind==Dispatch)
            s<<"if(op=="<<i<<"){float4 k=args["<<i<<"];\n#line 1 \""<<cellName(i)<<"\"\n"<<p.source[i]<<"\n#line 1 \"GPU grid\"\n}\n";
        s<<"}\n";
    }
    const char* signatures[]={"float3 surfaceOp(int op,float2 uv,uint id)",
        "Item computeOp(int op,Item item,uint id,uint count)",
        "float3 materialOp(int op,float3 p,inout float3 n,float3 v,float2 uv,float3 color,uint id)",
        "float3 screenOp(int op,float2 uv,float3 color)",
        "float3 curveOp(int op,Item item,float u,uint id,inout float width,inout float3 light)"};
    const char* fallback[]={"sphere(uv)","item","color","color","item.pos"};
    for(int stage=0;stage<(ribbons?5:4);stage++) {
        s<<signatures[stage]<<" {\n";
        for(int i=0;i<GSize;i++) {
            int k=ops[i].kind;
            int group=k==Surface?0:k==Generate||k==Modify||k==Feedback||k==Particles?1:k==Material?2:k==Backdrop||k==Texture||k==Canvas||k==Filter||k==Volume?3:k==Ribbon?4:-1;
            if(group!=stage) continue;
            s<<"\n    if ( op == "<<i<<" ) {\n        float4 k = args[ "<<i<<" ];";
            if(k==Feedback || k==Particles) s<<"\n        float dt = passData.w;\n        bool reset = passData.z == 0;";
            s<<"\n#line 1 \""<<cellName(i)<<"\"\n";
            std::istringstream lines(p.source[i]);
            std::string line;
            while(std::getline(lines,line)) s<<(line.empty()?"":"        ")<<line<<'\n';
            s<<"#line 1 \"GPU grid\"\n        return "<<fallback[stage]<<";\n    }\n";
        }
        s<<"return "<<fallback[stage]<<";}\n";
    }
    code=s.str();
    for(int i=0;i<GGrid;i++) {
        int kind=ops[i].kind;
        if(kind==Filter && ops[i].count<0) {gpuError=cellName(i)+" / Pass needs an optical event.";return false;}
        if(!p.source[i].empty()) {
            auto passes=passRoles(kind);
            if(!passes.empty()) appendPass(code,i,kind,passes.back(),p.source[i]);
        }
    }
    return true;
}
#include "events.h"
inline bool applyGpu(const Project& p,bool validate=false) {
    GpuOp ops[GSize];
    std::string code;
    EventMap mapping;
    if(!generate(p,code,ops,&mapping)) return false;
    static int installedMs;
    bool rebuild=code!=installed || (solverSize(ops) && installedMs!=p.lengthMs);
    if(validate || rebuild) {
        if(auto error=setGpuShaders(code.data(),(unsigned)code.size(),validate,solverSize(ops),p.duration())) {
            gpuError=error;
            if(validate) std::ofstream(".build-cache/shader.log")<<gpuError;
            return false;
        }
    }
    if(!validate) {
        // Preserve asynchronous readbacks across parameter edits. Invalidate
        // only when the program, routing or buffer dimensions change.
        bool changed=!gpuReady || rebuild;
        for(int i=0;i<GGrid && !changed;i++)
            changed=ops[i].kind!=live[i].kind || ops[i].count!=live[i].count ||
                    eventMap.origin[i]!=mapping.origin[i] || eventMap.call[i]!=mapping.call[i];
        if(changed) ++monitorGeneration;
        eventMap=mapping;
        installed=std::move(code); installedMs=p.lengthMs;
        std::copy_n(ops,GSize,live); gpuReady=true;
    }
    gpuError.clear();
    return true;
}
