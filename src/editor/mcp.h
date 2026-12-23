#pragma once
#include <nlohmann/json.hpp>
#include <sddl.h>
#pragma comment(lib,"advapi32.lib")

// All requests run at a frame boundary on the editor thread. Never expose a
// file path, shell or arbitrary command dispatcher to the transport.
namespace bridge {
using J=nlohmann::json;
static bool enabled=true;
static HANDLE pipe=INVALID_HANDLE_VALUE;
static ULONGLONG activity=0;
static std::string lastError;
static unsigned version=0,document=0;
static Project snapshot;
static void check(bool valid,const char* why) {if(!valid) throw std::runtime_error(why);}
static unsigned token() {
    if(document!=documentId) lastError.clear();
    if(document!=documentId || !sameDocument(project,snapshot)) {
        snapshot=project;document=documentId;++version;
    }
    return version;
}
static int index(const std::string& cell) {
    for(int i=0;i<GSize;i++) if(cellName(i)==cell) return i;
    throw std::runtime_error("Use A1-H32 for nodes or K1-K512 for camera keys.");
}
static float number(const J& value) {
    float f=value.get<float>();
    check(std::isfinite(f) && std::abs(f)<=1.e7f,"Invalid numeric value");return f;
}
static void setVector(float* v,const J& a) {
    check(a.is_array() && a.size()==4,"Expected four values.");
    for(int i=0;i<4;i++) v[i]=number(a[i]);
}
static std::string field(const J& a,size_t limit) {
    std::string s=a.get<std::string>();
    check(s.size()<=limit && s.find('\0')==s.npos && (limit>63 || s.find_first_of("\r\n")==s.npos),"Invalid text or length");
    return s;
}
static J node(int i,bool source) {
    auto& o=project.gpu[i];
    J out={{"cell",cellName(i)},{"type",gpuNames[o.kind]},{"name",project.stage[i]},
        {"resource",project.resource[i].data()},{"count",o.count},{"args",o.arg},{"aim",o.aim},{"bypass",project.muted[i]}};
    if(o.kind==Camera) out["ease"]=o.ease;
    if(source) {
        int role=0,k=passOwner(i,role);
        out["shader"]=k && project.source[i].empty()?passDefault(k,role):project.source[i];
        out["help"]=notes[o.kind].needs;
        if(o.kind==EventCall) {
            int root=definitionFor(project,i);
            if(root>=0) out["definition"]=cellName(root);
        }
    }
    return out;
}
static void change(Project& p,const J& op) {
    int i=index(op.at("cell"));
    std::string action=op.at("op");
    auto& a=p.gpu[i];
    if(action=="create") {
        check(!a.kind,"Cell occupied");
        std::string name=op.at("type");
        int kind=1;while(kind<GEnd && name!=gpuNames[kind]) ++kind;
        check(kind<GEnd && *gpuNames[kind] && (i>=GGrid)==(kind==Camera),"Invalid type or cell for this operator");
        createOp(p,i,kind);
    } else {
        check(a.kind!=0,"Empty cell");
        if(action=="delete") {
            p.gpu[i]={};p.source[i].clear();p.resource[i]={};p.stage[i].clear();p.muted[i]=false;return;
        }
        check(action=="update","Unknown edit");
    }
    for(auto& [key,v]:op.items()) {
        if(key=="cell" || key=="op" || (key=="type" && action=="create")) continue;
        if(key=="name") p.stage[i]=field(v,63);
        else if(key=="resource") {
            auto text=field(v,31);
            check(!text.empty() && text.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_0123456789")==text.npos,"Invalid resource identifier");
            strcpy_s(p.resource[i].data(),32,text.c_str());
        } else if(key=="args") setVector(a.arg,v);
        else if(key=="aim") setVector(a.aim,v);
        else if(key=="bypass") p.muted[i]=v.get<bool>();
        else if(key=="count") {
            check(v.is_number_integer() && v>=0 && v<=SegmentLimit && a.kind!=EventDef && a.kind!=Filter,"Invalid count");
            a.count=v.get<int>();
            if(a.kind==Camera) check(a.count<p.lengthMs,"Shot outside timeline");
        } else if(key=="ease") {
            check(a.kind==Camera && v.is_number_integer() && v>=0 && v<=2,"Invalid camera ease");
            a.ease=v.get<int>();
        } else if(key=="shader") {
            check(*defaults[a.kind] || !passRoles(a.kind).empty(),"This node has no shader");
            p.source[i]=field(v,16383);
        } else throw std::runtime_error("Unknown edit field: "+key);
    }
}
static std::string imageBytes(ID3D11Device* dev,ID3D11DeviceContext* ctx,int slot) {
    check(gpuReady && gpuError.empty(),"Graph unavailable. Check get_errors.");
    previewFx(project.fx,project.duration(),project.dofQuality);
    Monitor* m=monitorFrame(slot,0,0,0);
    auto view=preview(cursor,project.evaluate(cursor).data(),pass,simulationCurve(),flight.view());
    check(view!=nullptr,"Preview failed");
    if(slot>=0) view=m->texture;
    check(view!=nullptr,"No image for this operator. Select a Draw or a screen pass.");
    ID3D11Resource* src=nullptr;
    view->GetResource(&src);
    D3D11_TEXTURE2D_DESC desc{};
    static_cast<ID3D11Texture2D*>(src)->GetDesc(&desc);
    if(desc.Format!=DXGI_FORMAT_R16G16B16A16_FLOAT || UINT64(desc.Width)*desc.Height>8388608) {
        src->Release();throw std::runtime_error("Unsupported image format or size");
    }
    desc.Usage=D3D11_USAGE_STAGING;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    desc.BindFlags=desc.MiscFlags=0;
    ID3D11Texture2D* staging=nullptr;
    if(FAILED(dev->CreateTexture2D(&desc,nullptr,&staging))) {src->Release();throw std::runtime_error("Staging failed");}
    ctx->CopyResource(staging,src);src->Release();
    std::string data="RGBA "+std::to_string(desc.Width)+" "+std::to_string(desc.Height)+"\n";
    size_t pos=data.size();data.resize(pos+desc.Width*desc.Height*8);
    D3D11_MAPPED_SUBRESOURCE map{};
    if(FAILED(ctx->Map(staging,0,D3D11_MAP_READ,0,&map))) {staging->Release();throw std::runtime_error("Readback failed");}
    for(UINT y=0;y<desc.Height;y++) memcpy(data.data()+pos+y*desc.Width*8,(char*)map.pData+y*map.RowPitch,desc.Width*8);
    ctx->Unmap(staging,0);staging->Release();return data;
}
static std::string request(const J& r,ID3D11Device* dev,ID3D11DeviceContext* ctx) {
    std::string cmd=r.at("tool");
    J result;
    if(cmd=="project") {
        GpuOp pose{};
        if(flight.detached) pose=flight.pose;
        else if(cameraAt(live,cursor*1000,&pose)<0) pose={Camera,0,{6,0,0,2}};
        result={{"path",path},{"seconds",project.duration()},{"time",cursor},{"playing",playing},
            {"dirty",dirty},{"free_view",flight.detached},{"camera",{{"args",pose.arg},{"aim",pose.aim}}},
            {"selection",cellName(gpuSelection)},{"gpu_ready",gpuReady},{"pass",pass}};
    } else if(cmd=="graph") {
        result["nodes"]=J::array();
        for(int i=0;i<GSize;i++) if(project.gpu[i].kind) result["nodes"].push_back(node(i,false));
        result["types"]=gpuNames;
        auto values=project.evaluate(cursor);
        for(int i=0;i<project.ports();++i) result["signals"][targets[i]]=values[i];
        for(int i=0;i<project.keyCount;++i) {
            auto k=project.keys[i];
            result["curves"][targets[k.port]].push_back({{"ms",k.ms},{"value",k.value},{"ease",k.ease}});
        }
    } else if(cmd=="node") result=node(index(r.at("cell")),true);
    else if(cmd=="profile") {
        profileUntil=GetTickCount64()+4000;
        check(gpuReady && gpuError.empty(),"Graph unavailable");
        check(!nodeMonitor || !nodeMonitor->failed,"GPU timestamps unavailable");
        result["samples"]=nodeMonitor?nodeMonitor->samples:0;
        if(nodeMonitor && nodeMonitor->samples) {
            for(int i=0;i<ProfileSlots;i++) if(nodeMonitor->ms[i]>=0)
                result["milliseconds"][i==GGrid?"Post stack":cellName(i)]=nodeMonitor->ms[i];
        }
    }
    else if(cmd=="errors") result={{"editor",gpuError},{"last_rejected_edit",lastError}};
    else {
        check(!ui::IsAnyItemActive() && !flight.looking && !ui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopupId),"Editor is busy");
        if(cmd=="capture") {
            int slot=r.contains("cell")?index(r.at("cell")):-1;
            check(slot<GGrid,"Capture a grid operator, not a camera.");
            if(slot>=0 && project.gpu[slot].kind==EventCall) slot=eventMap.last[slot];
            return imageBytes(dev,ctx,slot);
        }
        if(cmd=="time") {
            float t=number(r.at("seconds"));
            check(t>=0 && t<=project.duration(),"Outside timeline");
            cursor=t;playing=r.value("playing",false);
        } else if(cmd=="camera") {
            if(r.contains("args")) {
                GpuOp pose{Camera};setVector(pose.arg,r.at("args"));setVector(pose.aim,r.at("aim"));
                check(pose.arg[0]>=.1f && pose.arg[3]>=.1f,"Invalid camera radius or lens");
                flight.reset();flight.begin(cursor,live);flight.pose=pose;playing=false;
            } else flight.reset();
        } else {
            check(r.at("revision")==token(),"Document changed. Read the graph again.");
            if(cmd=="edit") {
                const auto& edits=r.at("edits");
                check(edits.is_array() && !edits.empty() && edits.size()<=256,"Expected 1-256 edits");
                Project next=project;
                for(auto& op:edits) change(next,op);
                auto previous=gpuError;
                if(!applyGpu(next)) {lastError=gpuError;gpuError=previous;throw std::runtime_error(lastError);}
                project=std::move(next);dirty=true;needsApply=false;lastError.clear();
                gesture=0;recordEdit(0);
                if(gpuSelection>=GGrid && !project.gpu[gpuSelection].kind) selectCell(0);
            } else if(cmd=="undo" || cmd=="redo") {
                int delta=cmd=="undo"?-1:1;
                check(canStep(delta),"No history entry");stepHistory(delta);flight.reset();
            } else throw std::runtime_error("Unknown tool");
        }
        result={{"time",cursor},{"dirty",dirty},{"free_view",flight.detached}};
    }
    result["revision"]=token();result["pid"]=GetCurrentProcessId();
    return result.dump(-1,' ',false,J::error_handler_t::replace);
}
// Byte-mode framing: little-endian uint32 size, then UTF-8 JSON or raw RGBA16F.
// PIPE_NOWAIT keeps the UI responsive even when a client stops reading.
static HANDLE listen() {
    HANDLE tokenHandle=nullptr;
    if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&tokenHandle)) return INVALID_HANDLE_VALUE;
    alignas(TOKEN_USER) BYTE storage[512];DWORD size=0;
    BOOL ok=GetTokenInformation(tokenHandle,TokenUser,storage,sizeof storage,&size);
    CloseHandle(tokenHandle);
    LPSTR user=nullptr;
    if(!ok || !ConvertSidToStringSidA(reinterpret_cast<TOKEN_USER*>(storage)->User.Sid,&user)) return INVALID_HANDLE_VALUE;
    std::string acl="D:P(A;;GA;;;"+std::string(user)+")";
    LocalFree(user);
    PSECURITY_DESCRIPTOR sd=nullptr;
    if(!ConvertStringSecurityDescriptorToSecurityDescriptorA(acl.c_str(),SDDL_REVISION_1,&sd,nullptr)) return INVALID_HANDLE_VALUE;
    SECURITY_ATTRIBUTES sa={sizeof sa,sd,FALSE};
    std::string address="\\\\.\\pipe\\lazytool-v1-"+std::to_string(GetCurrentProcessId());
    auto h=CreateNamedPipeA(address.c_str(),PIPE_ACCESS_DUPLEX|FILE_FLAG_FIRST_PIPE_INSTANCE,
        PIPE_TYPE_BYTE|PIPE_READMODE_BYTE|PIPE_NOWAIT|PIPE_REJECT_REMOTE_CLIENTS,1,1<<20,1048580,0,&sa);
    LocalFree(sd);return h;
}
static void poll(ID3D11Device* dev,ID3D11DeviceContext* ctx) {
    static std::string input,output;
    static size_t sent=0;
    static bool connected=false;
    static ULONGLONG deadline=0;
    auto reset=[] {
        DisconnectNamedPipe(pipe);connected=false;input.clear();output.clear();sent=0;
    };
    if(!enabled) {
        if(pipe!=INVALID_HANDLE_VALUE) {reset();CloseHandle(pipe);pipe=INVALID_HANDLE_VALUE;}
        return;
    }
    if(pipe==INVALID_HANDLE_VALUE) pipe=listen();
    if(pipe==INVALID_HANDLE_VALUE) return;
    if(!connected) {
        if(!ConnectNamedPipe(pipe,nullptr)) {
            DWORD error=GetLastError();
            if(error==ERROR_NO_DATA) DisconnectNamedPipe(pipe);
            if(error!=ERROR_PIPE_CONNECTED) return;
        }
        connected=true;deadline=GetTickCount64()+15000;
    }
    DWORD available=0;
    if(GetTickCount64()>deadline || !PeekNamedPipe(pipe,nullptr,0,nullptr,&available,nullptr)) {reset();return;}
    if(output.empty()) {
        if(!available) return;
        char buf[65536];DWORD n=0;
        if(!ReadFile(pipe,buf,std::min<DWORD>(sizeof buf,available),&n,nullptr)) {reset();return;}
        input.append(buf,n);
        if(input.size()<4) return;
        DWORD len;memcpy(&len,input.data(),4);
        if(!len || len>1048576) {reset();return;}
        if(input.size()<4+len) return;
        std::string body;
        try { body=request(J::parse(input.begin()+4,input.begin()+4+len),dev,ctx); }
        catch(const std::exception& e) {body=J{{"error",e.what()}}.dump(-1,' ',false,J::error_handler_t::replace);}
        len=DWORD(body.size());output.assign(reinterpret_cast<char*>(&len),4);output+=body;
        activity=GetTickCount64();deadline=activity+30000;
    }
    if(sent<output.size()) {
        DWORD n=0;
        if(!WriteFile(pipe,output.data()+sent,DWORD(std::min<size_t>(1<<20,output.size()-sent)),&n,nullptr)) {reset();return;}
        sent+=n;
    }
}
}
