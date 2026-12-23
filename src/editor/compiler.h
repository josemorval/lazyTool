#pragma once
#include <compressapi.h>
#include <vector>
#include "gpu_graph.h"

// Only numeric data crosses from the project into the player source.
inline bool compileGraph(const Project& p,std::string* source=nullptr) {
    std::string code;
    GpuOp ops[GSize];
    if(!applyGpu(p,true) || !generate(p,code,ops)) return false;
    std::ofstream out(".build-cache/project.inc");
    out<<"// Timeline, post settings and node data for the standalone C player.\n";
    out<<std::setprecision(9)<<std::scientific;
    out<<"#define DOF_QUALITY "<<p.dofQuality<<"\n";
    out<<"#define PROJECT_SECONDS "<<p.duration()<<"f\n";
    out<<"static const float projectFx[FX_COUNT]={";
    for(float f:p.fx) out<<f<<"f,";
    out<<"};\n";
    out<<"static const struct { int kind,port; float amount,rate; } graph[]={\n";
    for(auto& n:p.grid) if(n.kind && (n.enabled || n.kind==Output))
        out<<"{"<<(n.enabled?n.kind:6)<<","<<(n.kind==Output||n.kind==Event?n.port:0)<<","<<n.amount<<"f,"<<n.rate<<"f},\n";
    out<<"{0,0,0,0}};\n";
    // Preserve column assignment even when unused operators are stripped.
    out<<"static const unsigned char column[]={";
    for(int i=0;i<slots;i++) {
        const Node& n=p.grid[i];
        if(n.kind && (n.enabled || n.kind==Output)) out<<i%columns<<",";
    }
    out<<"0};\nstatic const struct {int event;float start,length;} clips[]={\n";
    for(int i=0;i<p.count;i++) {
        auto& c=p.clips[i];
        out<<"{"<<c.event<<","<<c.start<<"f,"<<c.length<<"f},\n";
    }
    out<<"{-1,0,1}};\n";
    for(const auto& op:ops) if(op.kind==Pbd) out<<"#define GPU_SIMULATION "<<op.count<<"\n";
    out<<"#define KEY_COUNT "<<p.keyCount<<"\nstatic const MotionKey motionKeys[]={\n";
    for(int i=0;i<p.keyCount;i++) {
        auto k=p.keys[i];
        out<<"{"<<k.port<<","<<k.ms<<","<<k.ease<<","<<k.value<<"f},\n";
    }
    out<<"{-1}};\n";
    out<<"#include \"player_graph.h\"\n";
    {
        out<<"static GpuOp gpuOps[GSize];\nstatic const struct {int slot;GpuOp op;} packedOps[]={\n";
        for(auto& op:ops) {
            if(!op.kind) continue;
            out<<"// "<<cellName(int(&op-ops))<<"  "<<gpuNames[op.kind]<<"\n";
            out<<"{"<<(&op-ops)<<",{"<<op.kind<<","<<op.count<<",{";
            for(float a:op.arg) out<<a<<"f,";
            out<<"},{";
            for(float a:op.aim) out<<a<<"f,";
            out<<"},"<<op.ease<<"}},\n";
        }
        COMPRESSOR_HANDLE encoder;
        if(!CreateCompressor(COMPRESS_ALGORITHM_MSZIP,nullptr,&encoder)) return false;
        SIZE_T size=0;
        Compress(encoder,code.data(),code.size(),nullptr,0,&size);
        std::vector<unsigned char> packed(size);
        bool ok=size && Compress(encoder,code.data(),code.size(),packed.data(),size,&size);
        CloseCompressor(encoder);
        if(!ok) return false;
        packed.resize(size);
        out<<"{-1}};\nstatic unsigned char gpuSource["<<code.size()<<"];\nstatic const unsigned char packedGpu[]={\n";
        int n=0;
        for(unsigned char ch:packed) {
            out<<int(ch)<<",";
            if(++n%32==0) out<<'\n';
        }
        out<<"};\n";
    }
    if(source) *source=std::move(code);
    out.close();
    return !out.fail();
}
