#pragma once
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <array>
#include "../motion.h"
#include "../fx.h"

constexpr int columns=3, rows=12, slots=columns*rows;

inline const char* targets[]={"Light shaft","Bloom","Lens flare","Aperture","Exposure","Lens","Focus","Attraction","Bounce","Clouds","Sun"};
constexpr const char* events[]={"Rise","Pulse","Fall"};
enum Kind { Empty, Value, Gain, Wave, Event, Output };
constexpr const char* kinds[]={"Empty","Value","Multiply","Sine","Event","Output"};
struct Node {
    bool operator==(const Node&) const = default;
    int kind=Empty, port=0;
    float amount=1, rate=.5f;
    bool enabled=true;
};
struct Clip {
    int event=0;
    float start=0, length=2;
};
struct Project {
    float fx[FX_COUNT]=FX_DEFAULTS;
    int dofQuality=1;
    Node grid[slots]{};
    GpuOp gpu[GSize]{};
    std::string source[GSize];
    std::array<std::string,GSize> stage;
    std::array<char,32> resource[GSize]{};
    bool muted[GSize]{};
    void setupPost(int i,int kind) {
        auto& op=gpu[i];
        op={kind};
        if(kind<FxScene) {
            std::copy_n(fx+4*(kind-FxFocus),4,op.arg);
            if(kind==FxFocus) op.count=dofQuality;
            if(kind==FxFringe) op.aim[0]=fx[11];
        }
        if(kind==LayoutFrame) op={kind,0,{2,5,1,.48f}};
    }
    bool addPost() {
        const int chain[]={FxScene,FxShutter,FxFocus,FxFringe,FxFinish,FxBloom,FxLens,FxTone,FxFilm,FxOutput};
        for(int c=GCols-1;c>=0;--c) {
            int start=c;
            for(int i=c;i<GGrid;i+=GCols) if(gpu[i].kind) start=i+GCols;
            if(start!=c) start+=GCols;
            if(start+9*GCols>=GGrid) continue;
            for(int j=0;j<10;j++) setupPost(start+j*GCols,chain[j]);
            return true;
        }
        return false;
    }
    MotionKey keys[KeyLimit]{};
    int keyCount=0;
    Clip clips[32]{};
    int count=0;
    int lengthMs=27350;
    float duration() const {return lengthMs/1000.f;}
    int ports() const { return 11; }

    static Project initial() {
        Project p;
        for(int i=0;i<7;i++) {
            int k=(i/3)*9+i%3;
            p.grid[k]={Value};
            p.grid[k+columns*2]={Output,i};
        }
        p.grid[3]={Event,0,0};
        p.grid[4]={Gain};
        p.grid[5]={Event,1,0};
        p.clips[0]={0,1.64f,1.72f};
        p.clips[1]={1,6,2};
        p.clips[2]={1,15.5f,3.8f};
        p.count=3;
        return p;
    }

    float signal(int id,float t) const {
        float s=0;
        for(int i=0;i<count;i++) {
            const Clip& c=clips[i];
            float u=(t-c.start)/c.length;
            if(c.event!=id || u<0 || u>=1) continue;
            float f=id==1 ? std::sin(u*3.14159265f) : (id==0 ? u : 1-u);
            s=std::max(s,f*f*(3-2*f));
        }
        return s;
    }

    // Each column carries one scalar. An output publishes it, then starts a new chain.
    std::array<float,11> evaluate(float t,float* taps=nullptr) const {
        std::array<float,11> result;
        result.fill(1);
        float input[columns]={1,1,1};
        for(int i=0;i<slots;i++) {
            const Node& n=grid[i];
            float& v=input[i%columns];
            if(n.enabled) switch(n.kind) {
                case Value: v=n.amount; break;
                case Gain: v*=n.amount; break;
                case Wave: v+=n.amount*std::sin(t*n.rate*6.2831853f); break;
                case Event: v+=n.amount*signal(n.port,t); break;
                case Output: result[n.port]=std::clamp(v,(n.port==5 || n.port==6)?.15f:0.f,8.f); break;
            }
            if(taps) taps[i]=v;
            if(n.kind==Output) v=1;
        }
        for(int i=0;i<ports() && keyCount;i++)
            result[i]=sampleTrack(keys,keyCount,i,t*1000,result[i]);
        return result;
    }

    bool write(const char* path) const {
        std::ofstream file(path);
        file<<"STRATA11 "<<lengthMs<<' '<<count<<'\n'<<std::setprecision(9);
        for(auto& n:grid) file<<n.kind<<' '<<n.port<<' '<<n.amount<<' '<<n.rate<<' '<<n.enabled<<'\n';
        for(int i=0;i<count;i++) file<<clips[i].event<<' '<<clips[i].start<<' '<<clips[i].length<<'\n';
        for(int i=0;i<GSize;i++) {
            const auto& op=gpu[i];
            if(!op.kind) continue;
            file<<i<<' '<<std::quoted(resource[i].data())<<' '<<op.kind<<' '<<op.count<<' '<<muted[i];
            if(op.kind==Camera) file<<' '<<op.ease;
            for(float a:op.arg) file<<' '<<a;
            for(float a:op.aim) file<<' '<<a;
            file<<' '<<std::quoted(source[i])<<'\n';
        }
        file<<"-1\n";
        for(int i=0;i<28;i++) file<<fx[i]<<' ';
        file<<'\n';
        file<<keyCount<<'\n';
        for(int i=0;i<keyCount;i++) {
            auto k=keys[i];
            file<<k.port<<' '<<k.ms<<' '<<k.ease<<' '<<k.value<<'\n';
        }
        file<<"POSTSTACK\n";
        file<<"FRINGE "<<fx[28]<<' '<<fx[29]<<' '<<fx[30]<<' '<<fx[31]<<'\n';
        if(dofQuality!=1) file<<"DOF "<<dofQuality<<'\n';
        for(int i=0;i<GSize;i++) if(gpu[i].kind && !stage[i].empty())
            file<<"STAGE "<<i<<' '<<std::quoted(stage[i])<<'\n';
        file.close();
        return !file.fail();
    }
    bool read(const char* path) {
        Project p;
        std::ifstream file(path);
        std::string tag;
        if(!(file>>tag>>p.lengthMs>>p.count) || tag!="STRATA11" ||
           p.lengthMs<2000 || p.count<0 || p.count>32) return false;
        for(int i=0;i<slots;i++) {
            Node& n=p.grid[i];
            if(!(file>>n.kind>>n.port>>n.amount>>n.rate>>n.enabled) || n.kind<0 || n.kind>Output ||
               n.port<0 || n.port>=(n.kind==Event?3:p.ports()) || !(std::abs(n.amount)<=8 && n.rate>=0 && n.rate<=8)) return false;
        }
        for(int i=0;i<p.count;i++) {
            Clip& c=p.clips[i];
            if(!(file>>c.event>>c.start>>c.length) || c.event<0 || c.event>2 ||
               !(c.start>=0 && c.length>=.049f && c.start+c.length<=p.duration()+.0001f)) return false;
        }
        for(;;) {
            int i;
            std::string name;
            if(!(file>>i)) return false;
            if(i==-1) break;
            if(i<0 || i>=GSize || p.gpu[i].kind || !(file>>std::quoted(name)) || name.size()>31) return false;
            std::copy(name.begin(),name.end(),p.resource[i].begin());
            auto& op=p.gpu[i];
            if(!(file>>op.kind>>op.count>>p.muted[i]) || op.kind<0 || op.kind==24 || op.kind>=GEnd) return false;
            if(!op.kind || (i>=GGrid)!=(op.kind==Camera)) return false;
            if(op.kind==Camera && (!(file>>op.ease) || op.ease<0 || op.ease>2)) return false;
            for(float& a:op.arg) if(!(file>>a) || !std::isfinite(a)) return false;
            for(float& a:op.aim) if(!(file>>a) || !std::isfinite(a)) return false;
            if(!(file>>std::quoted(p.source[i])) || p.source[i].size()>16383 ||
                p.source[i].find('\0')!=std::string::npos) return false;
        }
        for(int i=0;i<28;i++)
            if(!(file>>p.fx[i]) || !std::isfinite(p.fx[i]) || std::abs(p.fx[i])>100) return false;
        if(p.fx[24]<0 || p.fx[24]>50 || p.fx[25]<1 || p.fx[25]>8 ||
           p.fx[26]<0 || p.fx[26]>1 || p.fx[27]<0 || p.fx[27]>4) return false;
        if(!(file>>p.keyCount) || p.keyCount<0 || p.keyCount>KeyLimit) return false;
        for(int i=0;i<p.keyCount;i++) {
            auto& k=p.keys[i];
            if(!(file>>k.port>>k.ms>>k.ease>>k.value) || k.port<0 || k.port>=p.ports() ||
               k.ms<0 || k.ms>p.lengthMs || k.ease<0 || k.ease>2 ||
               !(k.value>=(k.port==5 || k.port==6?.15f:0.f) && k.value<=8)) return false;
            for(int j=0;j<i;j++) if(p.keys[j].port==k.port && p.keys[j].ms==k.ms) return false;
        }
        bool stack=false,hasQuality=false,hasFringe=false;
        while((file>>std::ws) && !file.eof()) {
            if(!(file>>tag)) return false;
            if(tag=="POSTSTACK") stack=true;
            else if(tag=="DOF" && !hasQuality) {
                if(!(file>>p.dofQuality) || p.dofQuality<0 || p.dofQuality>2) return false;
                hasQuality=true;
            } else if(tag=="FRINGE" && !hasFringe) {
                for(int i=28;i<32;i++)
                    if(!(file>>p.fx[i]) || !std::isfinite(p.fx[i]) || p.fx[i]<(i==28?.25f:0.f)
                       || p.fx[i]>(i==28?5.f:1.f)) return false;
                hasFringe=true;
            } else if(tag=="STAGE") {
                int i;
                if(!(file>>i) || i<0 || i>=GSize || !p.gpu[i].kind || !p.stage[i].empty()) return false;
                auto& name=p.stage[i];
                if(!(file>>std::quoted(name)) || name.empty() || name.size()>63 ||
                   name.find_first_of("\r\n")!=std::string::npos || name.find('\0')!=std::string::npos) return false;
            } else return false;
        }
        if(!stack && !p.addPost()) return false;
        *this=p;
        return true;
    }
};
