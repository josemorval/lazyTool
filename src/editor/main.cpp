#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include "imgui.h"
#include "imgui_internal.h"
#include "backends/imgui_impl_win32.h"
#include "backends/imgui_impl_dx11.h"
#include "project.h"
#include <cstdio>

extern "C" void previewWire(float);
extern "C" void previewFx(const float*,float,int);
extern "C" unsigned stateHash(int step);
extern "C" int startRenderer(HWND, int, int, ID3D11Device**, ID3D11DeviceContext**, IDXGISwapChain**);
extern "C" ID3D11ShaderResourceView* preview(float,const float*,int,const float*,const GpuOp*);
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND,UINT,WPARAM,LPARAM);
namespace ui=ImGui;
using V=ImVec2;
static Project project=Project::initial();
static constexpr const char* scenes[]={"Strata","Orbital","Vesper","Chamber","Flux","FluxEvents","Faultline","Prisma","Abyss","Marea","Relay","Confluence","Caldera"};
static int selected=5,clip=-1,pass=0;
static bool wireframe=false;
static float wireOpacity=.48f;
static float cursor=2.24f;
static bool playing=false,dirty=false,resetLayout=false;
static const char* status="Ready";
#include "console_ui.h"
#include <vector>
#include "brand.h"
static constexpr ImU32 palette[]={0,cyan,pink,blue,lemon,green};
#include "files.h"
#include "video.h"
#include "post_ui.h"
#include "gpu_ui.h"
#include "grid_test.h"
#include "monitor_ui.h"
#include "help_ui.h"
static void changeKind(Node& n,int k) {
    n=Node{k};
    if(k==Event || k==Wave) n.amount=.5f;
    dirty=true;
}
static void operatorsPanel() {
    ui::Begin("Operators");
    float section=(ui::GetContentRegionAvail().x-7)/2;
    {
        if(keyButton("GPU",gpuPage,V(section,25))) {gpuPage=true;clip=-1;}
        ui::SameLine();
    }
    if(keyButton("PARAMS",!gpuPage,V(section,25))) {gpuPage=false;clip=-1;}
    ui::Separator();
    if(gpuPage) {gpuGrid();ui::End();return;}
    blockKeys();
    ui::TextDisabled("SCENE PARAMETERS");
    ui::Separator();
    float taps[slots];
    project.evaluate(cursor,taps);
    float w=std::max(98.f,(ui::GetContentRegionAvail().x-12)/3);
    auto* draw=ui::GetWindowDrawList();
    ui::PushStyleVar(ImGuiStyleVar_ItemSpacing,V(6,4));
    V start=ui::GetCursorScreenPos();
    for(int i=0;i<slots;i++) {
        ui::PushID(i);
        Node& n=project.grid[i];
        if(i%columns) ui::SameLine();
        V a=ui::GetCursorScreenPos(), b(a.x+w,a.y+38);
        ui::InvisibleButton("op",V(w,38));
        bool hover=ui::IsItemHovered();
        gridPress(i);
        bool focus=paramMarks[i] && clip<0;
        ImU32 color=n.enabled?palette[n.kind]:IM_COL32(118,126,133,255);
        draw->AddRectFilled(a,b,hover?IM_COL32(58,51,48,255):n.kind?graphite:ink,0);
        if(n.kind) {
            draw->AddRectFilled(a,V(a.x+3,b.y),color,2);
            const char* name=n.kind==Output?targets[n.port]:n.kind==Event?events[n.port]:kinds[n.kind];
            draw->AddText(V(a.x+7,a.y+3),color,name);
            char buf[40];
            std::snprintf(buf,sizeof buf,"%s  %.2f",n.enabled?(n.kind==Output?"OUT":n.kind==Event?"EV":"="):"OFF",taps[i]);
            draw->AddText(V(a.x+7,a.y+19),IM_COL32(213,188,166,255),buf);
        } else if(hover || focus) draw->AddText(V(a.x+w*.5f-4,a.y+9),dim,"+");
        if(focus) draw->AddRect(a,b,n.kind?accent:IM_COL32(235,158,92,92),0);
        if(ui::BeginPopupContextItem("nodeMenu")) {
            blockMenu();ui::Separator();
            for(int j=0;j<=Output;j++) if(ui::MenuItem(kinds[j])) {pick(i);changeKind(n,j);}
            ui::EndPopup();
        }
        ui::PopID();
    }
    ui::PopStyleVar();
    finishGridInput(start,w+6,42,w,38);
    ui::TextDisabled("Shift Range   Ctrl Toggle   RMB Menu");
    ui::End();
}
static void inspector() {
    ui::Begin("Inspector");
    ui::PushItemWidth(-1);
    if(clip>=0) {
        Clip& c=project.clips[clip];
        ui::TextDisabled("EVENT   /   %02d",clip+1);
        dirty|=ui::Combo("##event",&c.event,events,3);
        ui::TextUnformatted("Start");
        dirty|=ui::SliderFloat("##start",&c.start,0,project.duration()-c.length,"%.2f s",ImGuiSliderFlags_AlwaysClamp);
        ui::TextUnformatted("Length");
        dirty|=ui::SliderFloat("##length",&c.length,.05f,project.duration()-c.start,"%.2f s",ImGuiSliderFlags_AlwaysClamp);
        if(ui::Button("Duplicate") && project.count<32) {
            Clip copy=c;
            copy.start=std::min(project.duration()-c.length,c.start+c.length);
            clip=project.count++;
            project.clips[clip]=copy; dirty=true;
        }
        if(ui::Button("Delete clip")) {
            for(int j=clip;j<project.count-1;j++) project.clips[j]=project.clips[j+1];
            project.count--; clip=-1; dirty=true;
        }
    }
    else if(gpuPage) {gpuInspector();}
    else {
        Node& n=project.grid[selected];
        ui::TextDisabled("CELL   /   %c%02d",'A'+selected%3,selected/3+1);
        int k=n.kind;
        if(ui::Combo("##type",&k,kinds,6)) changeKind(n,k);
        if(k) dirty|=ui::Checkbox("Enabled",&n.enabled);
        if(k==Output) dirty|=ui::Combo("##target",&n.port,targets,project.ports());
        if(k==Event) dirty|=ui::Combo("##signal",&n.port,events,3);
        if(k && k!=Output) {
            ui::TextUnformatted(k==Event || k==Wave?"Amplitude":"Amount");
            dirty|=ui::SliderFloat("##amount",&n.amount,k>=Wave?-4.f:0.f,4,"%.3f",ImGuiSliderFlags_AlwaysClamp);
            if(k==Wave) {
                ui::TextUnformatted("Frequency");
                dirty|=ui::SliderFloat("##freq",&n.rate,0,4,"%.2f Hz",ImGuiSliderFlags_AlwaysClamp);
            }
        }
        if(k==Event) ui::TextWrapped("Matching clips add this envelope to the input. Negative values reduce it.");
    }
    ui::Spacing(); ui::Separator(); ui::TextColored(rgb(amber),"LIVE OUTPUT");
    auto vals=project.evaluate(cursor);
    for(int i=0;i<project.ports();i++) {
        ui::PushID(800+i);
        float w=ui::GetContentRegionAvail().x;
        V a=ui::GetCursorScreenPos();
        auto* d=ui::GetWindowDrawList();
        ui::Dummy(V(w,14));
        d->PushClipRect(a,V(a.x+std::min(w-62,112.f),a.y+16),true);
        d->AddText(a,paper,targets[i]);d->PopClipRect();
        if(ui::IsItemHovered()) ui::SetTooltip("%s   %.3f",targets[i],vals[i]);
        char value[24];snprintf(value,sizeof value,"%.2f",vals[i]);
        d->AddText(V(a.x+w-ui::CalcTextSize(value).x,a.y),amber,value);
        int bars=int((w-178)/6);
        for(int j=0;j<bars;j++) {
            float x=a.x+114+6*j;
            d->AddRectFilled(V(x,a.y+4),V(x+4,a.y+12),j<fabsf(vals[i])*bars*.5f?accent:graphite);
        }
        ui::PopID();
    }
    ui::PopItemWidth(); ui::End();
}

#include "flight.h"
static void chooseShot(int slot) {
    flight.reset();
    selectCell(slot);gpuPage=true;shaderOpen=false;
}
#include "motion_ui.h"
static void timeline() {
    ui::Begin("Timeline");
    if(ui::Button("|<",V(38,25))) {cursor=0;playing=false;}
    ui::SameLine();
    if(keyButton(playing?"II PAUSE":"> PLAY",true,V(91,25))) playing=!playing;
    ui::SameLine(); ui::TextColored(rgb(amber)," %06.3f / %06.3f s ",cursor,project.duration());
    ui::SameLine();
    static double seconds;
    if(ui::Button("Duration")) {
        seconds=project.lengthMs/1000.0;
        ui::OpenPopup("Production length");
    }
    if(ui::BeginPopup("Production length")) {
        ui::InputDouble("Seconds",&seconds,0,0,"%.3f");
        int minimum=2000;
        for(auto& op:project.gpu) if(op.kind==Camera) minimum=std::max(minimum,op.count+1);
        for(int i=0;i<project.keyCount;i++) minimum=std::max(minimum,project.keys[i].ms);
        for(int i=0;i<project.count;i++) {
            auto& c=project.clips[i];
            minimum=std::max(minimum,int(std::ceil((c.start+c.length)*1000.0)));
        }
        bool valid=seconds>=minimum/1000.0 && seconds<=2147483.647;
        if(!valid) ui::TextWrapped("Keep all clips and keys. Range %.3f to 2147483.647 s.",minimum/1000.);
        ui::BeginDisabled(!valid);
        if(ui::Button("Apply")) {
            project.lengthMs=int(std::round(seconds*1000));
            cursor=std::min(cursor,project.duration());
            dirty=needsApply=true;
            ui::CloseCurrentPopup();
        }
        ui::EndDisabled();
        ui::EndPopup();
    }
    ui::SameLine();
    if(ui::Button(flight.detached?"Key view":"+ Camera")) captureView();
    ui::SetItemTooltip("Save the visible pose at the playhead. An existing shot at this time will be updated.");
    {
        ui::SameLine();if(ui::Button("Shots")) ui::OpenPopup("ShotsMenu");
        if(ui::BeginPopup("ShotsMenu")) {
            for(int i=GGrid;i<GSize;i++) if(project.gpu[i].kind==Camera) {
                char title[48];snprintf(title,sizeof title,"K%02d  %6.3fs %s",i-GGrid+1,project.gpu[i].count*.001,project.muted[i]?"OFF":"");
                if(ui::Selectable(title,gpuSelection==i)) {chooseShot(i);cursor=project.gpu[i].count*.001f;playing=false;}
            }
            ui::EndPopup();
        }
    }
    motionToolbar();
    float width=std::max(320.f,ui::GetContentRegionAvail().x);
    V a=ui::GetCursorScreenPos();
    float x=a.x+66, scale=(width-70)/project.duration();
    auto* d=ui::GetWindowDrawList();
    ui::InvisibleButton("tracks",V(width,119));
    bool selectCut=ui::IsItemClicked() && ui::GetIO().MousePos.y>=a.y+23 && ui::GetIO().MousePos.y<a.y+45;
    float t=std::clamp((ui::GetIO().MousePos.x-x)/scale,0.f,project.duration());
    static float grab=0;
    static int drag=-1;
    bool trackClick=ui::IsItemClicked(),trackActive=ui::IsItemActive();
    bool trackHover=ui::IsItemHovered();
    bool inCurve=curveView && ui::GetIO().MousePos.y>=a.y+46;
    static bool editingCurve=false;
    static int movingShot=-1;
    if(trackClick) {
        editingCurve=inCurve;
        movingShot=-1;
        if(selectCut) for(int i=GGrid;i<GSize;i++) if(project.gpu[i].kind && !project.muted[i] &&
            fabsf(x+project.gpu[i].count*.001f*scale-ui::GetIO().MousePos.x)<6) {
            movingShot=i;chooseShot(i);break;
        }
        int row=int((ui::GetIO().MousePos.y-a.y-48)/23);
        drag=-1;
        if(!curveView && ui::GetIO().MousePos.y>=a.y+48) {
            for(int i=0;i<project.count;i++) {
                auto& c=project.clips[i];
                if(row==c.event && t>=c.start && t<=c.start+c.length) {clip=drag=i; grab=t-c.start;}
            }
        }
    }
    if(trackActive) {
        playing=false;
        if(movingShot>=0) {
            int& ms=project.gpu[movingShot].count;
            if(ui::IsMouseDragging(0)) {
                int target=std::min(project.lengthMs-1,int(t*1000+.5f));
                if(cameraTimeFree(movingShot,target)) {ms=target;editGpu();}
            }
            cursor=ms*.001f;
        } else if(!editingCurve && drag<0) cursor=t;
        else if(!editingCurve && ui::IsMouseDragging(0)) {
            auto& c=project.clips[drag];
            c.start=std::clamp(t-grab,0.f,project.duration()-c.length);
            dirty=true;
        }
    }
    constexpr ImU32 lane[]={cyan,green,pink};
    for(int i=0;i<4;i++) d->AddRectFilled(V(x,a.y+23+i*23),V(a.x+width,a.y+44+i*23),ink);
    // Bound the number of grid lines by screen width.
    int tick=1;
    while(scale*tick<10) tick*=2;
    for(int i=0;i<project.duration();i+=tick) {
        float px=x+i*scale;
        d->AddLine(V(px,a.y+17),V(px,a.y+116),graphite);
        char label[16]; std::snprintf(label,sizeof label,"%02d",i);
        if((i/tick)%int(std::ceil(64.f/(tick*scale)))==0) d->AddText(V(px+2,a.y),dim,label);
    }
    d->AddText(V(a.x,a.y+25),accent,"Camera");
    {
        int start=0;
        while(start<project.lengthMs) {
            int end=project.lengthMs,slot=-1;
            for(int i=0;i<GSize;i++) if(!project.muted[i] && project.gpu[i].kind==Camera) {
                int ms=project.gpu[i].count;
                if(ms==start) slot=i;
                if(ms>start && ms<end) end=ms;
            }
            float l=x+start*.001f*scale,r=x+end*.001f*scale;
            if(selectCut && movingShot<0 && slot>=0 && t*1000>=start && t*1000<end) chooseShot(slot);
            if(r-l>2) d->AddRectFilled(V(l,a.y+23),V(r-2,a.y+44),cursor*1000>=start && cursor*1000<end?
                IM_COL32(164,69,14,255):IM_COL32(66,47,37,255),0);
            bool named=slot>=0 && !project.stage[slot].empty();
            if(r-l>(slot<0?65:26)) {
                d->PushClipRect(V(l,a.y+23),V(r-2,a.y+44),true);
                d->AddText(V(l+5,a.y+26),IM_COL32_WHITE,slot<0?"Default":named?project.stage[slot].c_str():cellName(slot).c_str());
                d->PopClipRect();
            }
            if(slot>=0) {
                d->AddCircleFilled(V(l,a.y+33),4,slot==gpuSelection?paper:amber);
                int mode=project.gpu[slot].ease;
                if(!named && r-l>85 && end<project.lengthMs) d->AddText(V(l+36,a.y+26),amber,mode==2?"Spline":mode?"Linear":"Hold");
            }
            start=end;
        }
    }
    if(curveView) drawCurve(a,x,scale,t,trackClick && editingCurve,trackActive && editingCurve,trackHover && inCurve);
    else {
    for(int i=0;i<3;i++) d->AddText(V(a.x,a.y+51+i*23),lane[i],events[i]);
    for(int i=0;i<project.count;i++) {
        auto& c=project.clips[i];
        float y=a.y+48+c.event*23,l=x+c.start*scale,r=l+c.length*scale;
        d->AddRectFilled(V(l,y),V(r,y+20),(lane[c.event]&0xffffff)|0x44000000,0);
        if(clip==i) d->AddRect(V(l,y),V(r,y+20),amber,3);
        for(int j=0;j<=32;j++) {
            float u=j/32.f;
            float f=c.event==1?std::sin(u*3.14159265f):c.event==0?u:1-u;
            d->PathLineTo(V(l+(r-l)*u,y+18-16*f*f*(3-2*f)));
        }
        d->PathStroke(lane[c.event],1.5f);
    }
    }
    float px=x+cursor*scale;
    d->AddTriangleFilled(V(px-5,a.y),V(px+5,a.y),V(px,a.y+8),accent);
    d->AddLine(V(x+cursor*scale,a.y),V(x+cursor*scale,a.y+118),accent,2);
    ui::End();
}
static void layout() {
    auto id=ui::GetID("StrataDock");
    auto* vp=ui::GetMainViewport();
    if(!ui::DockBuilderGetNode(id) || resetLayout) {
        resetLayout=false;
        ui::DockBuilderRemoveNode(id);
        ui::DockBuilderAddNode(id,ImGuiDockNodeFlags_DockSpace);
        ui::DockBuilderSetNodeSize(id,vp->WorkSize);
        ImGuiID middle=id;
        float width=std::max(1.f,vp->WorkSize.x);
        float leftWidth=std::min(width*.33f,std::clamp(width*.27f,390.f,510.f));
        float rightWidth=std::min(width*.23f,std::clamp(width*.18f,250.f,340.f));
        auto bottom=ui::DockBuilderSplitNode(middle,ImGuiDir_Down,std::clamp(207.f/std::max(1.f,vp->WorkSize.y),.16f,.31f),nullptr,&middle);
        auto left=ui::DockBuilderSplitNode(middle,ImGuiDir_Left,leftWidth/width,nullptr,&middle);
        auto right=ui::DockBuilderSplitNode(middle,ImGuiDir_Right,rightWidth/(width-leftWidth),nullptr,&middle);
        ui::DockBuilderDockWindow("Operators",left);
        ui::DockBuilderDockWindow("Inspector",right);
        ui::DockBuilderDockWindow("Timeline",bottom);
        ui::DockBuilderDockWindow("Viewport",middle);
        ui::DockBuilderFinish(id);
    }
    ui::DockSpaceOverViewport(id,vp);
}
#include "chrome.h"
#include "mcp.h"
static void panels() {
    auto& io=ui::GetIO();
    if(flight.document!=documentId) flight.reset();
    if(flight.looking && (!ui::IsMouseDown(1) || io.AppFocusLost || GetForegroundWindow()!=owner)) flight.release();
    if(flight.detached && !io.WantTextInput && ui::IsKeyPressed(ImGuiKey_Escape,false) &&
       !ui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopupId)) flight.reset();
    if(!flight.looking && io.KeyCtrl && ui::IsKeyPressed(ImGuiKey_S,false)) save(io.KeyShift);
    if(ui::IsKeyPressed(ImGuiKey_F7,false)) exportRequested=true;
    if(!io.WantTextInput && !flight.looking) {
        if(io.KeyCtrl && !ui::IsAnyItemActive()) {
            if(ui::IsKeyPressed(ImGuiKey_Z,false)) stepHistory(io.KeyShift?1:-1);
            if(ui::IsKeyPressed(ImGuiKey_Y,false)) stepHistory(1);
        }
        if(ui::IsKeyPressed(ImGuiKey_F1,false)) helpOpen=!helpOpen;
        if(ui::IsKeyPressed(ImGuiKey_F3,false)) wireframe=!wireframe;
        if(ui::IsKeyPressed(ImGuiKey_F4,false)) monitorOpen=!monitorOpen;
        if(ui::IsKeyPressed(ImGuiKey_Space,false)) playing=!playing;
        if(io.KeyCtrl && ui::IsKeyPressed(ImGuiKey_N,false)) newScene();
        if(io.KeyCtrl && ui::IsKeyPressed(ImGuiKey_O,false)) openFile();
        if(ui::IsKeyPressed(ImGuiKey_Home)) cursor=0;
    }
    // Keep fractional time even when the float playhead is hours into a show.
    static double clockSeconds=0;
    if(float(clockSeconds)!=cursor) clockSeconds=cursor;
    if(playing) {
        clockSeconds=std::fmod(clockSeconds+io.DeltaTime,project.lengthMs*0.001);
        cursor=float(clockSeconds);
    }
    ui::PushStyleVar(ImGuiStyleVar_FramePadding,V(7,10));
    if(ui::BeginMainMenuBar()) {
        wordmark();
        if(ui::BeginMenu("File")) {
            if(ui::MenuItem("New empty scene","Ctrl+N")) newScene();
            for(bool sample:{false,true}) if(ui::BeginMenu(sample?"Samples":"Templates")) {
                WIN32_FIND_DATAA data;
                HANDLE files=FindFirstFileA(sample?"samples/*.project":"templates/*.project",&data);
                std::vector<std::string> names;
                if(files!=INVALID_HANDLE_VALUE) {
                    do {
                        if(!(data.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)) names.emplace_back(data.cFileName);
                    } while(FindNextFileA(files,&data));
                    FindClose(files);
                }
                std::sort(names.begin(),names.end());
                for(const auto& name:names)
                    if(ui::MenuItem(name.substr(0,name.size()-8).c_str()) && confirmChange())
                        openTemplate(name,sample);
                ui::EndMenu();
            }
            if(ui::MenuItem("Open","Ctrl+O")) openFile();
            if(ui::MenuItem("Save","Ctrl+S")) save();
            if(ui::MenuItem("Save as","Ctrl+Shift+S")) save(true);
            ui::EndMenu();
        }
        editMenu();
        if(ui::BeginMenu("View")) {
            ui::MenuItem("Wireframe","F3",&wireframe);
            ui::MenuItem("Node help","F1",&helpOpen);
            ui::MenuItem("GPU Monitor","F4",&monitorOpen);
            ui::MenuItem("Local MCP",nullptr,&bridge::enabled);
            if(ui::MenuItem("Reset layout")) resetLayout=true;
            ui::EndMenu();
        }
        if(ui::MenuItem("Export EXE / MP4 [F7]")) exportRequested=true;
        ui::MenuItem("Help","F1",&helpOpen);
        if(bridge::activity && GetTickCount64()-bridge::activity<2500)
            ui::TextColored(rgb(amber),"MCP");
        ui::Separator();
        std::string file=path.empty()?"Untitled":path.substr(path.find_last_of("/\\")+1);
        dragLeft=int(ui::GetCursorPosX());
        if(ui::GetWindowWidth()-dragLeft>300) {
            ui::PushClipRect(V(float(dragLeft),0),V(ui::GetWindowWidth()-290,ui::GetFrameHeight()),true);
            ui::TextColored(rgb(amber),"%s%s",file.c_str(),dirty?" *":"");
            ui::TextDisabled(" / %s",status);
            ui::PopClipRect();
        }
        titleControls();
        ui::EndMainMenuBar();
    }
    ui::PopStyleVar();
    pollVideo();
    if(exportRequested) { ui::OpenPopup("Export demo"); exportRequested=false; }
    if(ui::BeginPopupModal("Export demo",nullptr,ImGuiWindowFlags_AlwaysAutoResize)) {
        ui::TextDisabled("STANDALONE EXE   /   build/demos");
        resolutionCombo("Render resolution",exportSize);
        ui::Checkbox("Export C and HLSL source with rebuild script",&exportSource);
        ui::Checkbox("Borderless fullscreen",&exportFull);
        if(exportFull) ui::TextDisabled("Scaled to fill the primary display.");
        ui::SetNextItemWidth(310);
        ui::Combo("Playback",&playbackMode,"Interactive - loop with controls\0Loop without controls\0Play once - exit\0Play once - hold black until Esc\0");
        if(playbackMode==0) {
            ui::TextUnformatted("1 Final   2 Scene   3 Depth   4 Bloom   5 Wireframe");
            ui::TextUnformatted("Space Pause   R Restart   F Stats   H / F1 Help");
        }
        ui::TextDisabled("Esc always exits. Export saves the project.");
        ui::Separator();
        if(ui::Button("Export EXE",V(140,0))) {
            ui::CloseCurrentPopup();
            if(save()) buildPlayer();
        }
        ui::SameLine();
        if(ui::Button("Close") || ui::IsKeyPressed(ImGuiKey_Escape)) ui::CloseCurrentPopup();
        videoPanel();
        ui::EndPopup();
    }
    layout();
    timeline();
    operatorsPanel();
    shaderPanel();
    ui::PushStyleColor(ImGuiCol_WindowBg,ink);
    ui::Begin("Viewport");
    ui::PopStyleColor();
    float viewWidth=ui::GetContentRegionAvail().x;
    ui::SetNextItemWidth(viewWidth<810?132.f:158.f);
    ui::Combo("##view",&pass,"Final composite\0Scene HDR\0Bloom\0Lens optics\0Depth\0Focus map\0DOF only\0Bright pass\0Grade input\0Six-ray only\0Fringe only\0");
    if(ui::GetContentRegionAvail().x>ui::GetItemRectSize().x+110) ui::SameLine();
    ui::Checkbox("Wireframe",&wireframe);
    ui::SetItemTooltip("F3   Overlay visible triangles in the preview only");
    if(wireframe) {
        if(ui::GetContentRegionAvail().x>ui::GetItemRectSize().x+110) ui::SameLine();
        ui::SetNextItemWidth(96);
        ui::SliderFloat("##wireOpacity",&wireOpacity,.05f,1.f,"Alpha %.2f",ImGuiSliderFlags_AlwaysClamp);
        ui::SetItemTooltip("Wireframe opacity");
    }
    if(flight.document!=documentId) flight.reset();
    if(flight.detached) {
        if(ui::GetContentRegionAvail().x>300) ui::SameLine();
        if(ui::SmallButton("Back to shot")) flight.reset();
        ui::SameLine();
        ui::TextColored(rgb(amber),"Fly  %.2f u/s",flight.speed);
    }
    if(ui::GetItemRectMax().x+116<ui::GetWindowPos().x+ui::GetWindowWidth()) ui::SameLine();
    if(ui::SmallButton("Navigation ?")) openNavigationHelp();
    ui::SetItemTooltip("F1 > Navigation   |   Right mouse to fly, middle to pan, F to focus");
    if(ui::GetItemRectMax().x+110<ui::GetWindowPos().x+ui::GetWindowWidth()) {
        ui::SameLine(viewWidth-78);
        ui::TextDisabled("1280 x 720");
    }
    previewWire(wireframe?wireOpacity:0);
    ui::Separator();
    V avail=ui::GetContentRegionAvail();
    float w=std::min(avail.x,avail.y*16/9);
    Monitor* monitor=nullptr;
    if(needsApply) {
        status=applyGpu(project)?"Shader ready":"Check GPU grid";
        needsApply=false;
    }
    if(!gpuReady) ui::TextWrapped("%s",gpuError.c_str());
    else if(w>1) {
        V pos=ui::GetCursorPos();
        ui::SetCursorPos(V(pos.x+(avail.x-w)/2,pos.y+(avail.y-w*9/16)/2));
        V imageSize(w,w*9/16);
        V imageStart=ui::GetCursorScreenPos();
        ui::InvisibleButton("##cameraControl",imageSize,ImGuiButtonFlags_MouseButtonLeft|ImGuiButtonFlags_MouseButtonRight|ImGuiButtonFlags_MouseButtonMiddle);
        viewportCamera();
        previewFx(project.fx,project.duration(),project.dofQuality);
        monitor=beginMonitor();
        auto srv=preview(cursor,project.evaluate(cursor).data(),pass,simulationCurve(),flight.view());
        if(!srv) monitor=nullptr;
        else focusUnderCursor();
        ui::GetWindowDrawList()->AddImage((ImTextureID)(uintptr_t)srv,imageStart,V(imageStart.x+w,imageStart.y+imageSize.y));
        V a=ui::GetItemRectMin(),b=ui::GetItemRectMax();
        auto* draw=ui::GetWindowDrawList();
        if(flight.detached && w>260) {
            const char* hint=flight.looking?"WASD move   Q/E down/up   Shift boost   Wheel speed":"LMB orbit   MMB pan   F focus   Esc return";
            V size=ui::CalcTextSize(hint);
            if(size.x+32<w) {
                draw->AddRectFilled(V(a.x+8,b.y-size.y-16),V(a.x+24+size.x,b.y-4),IM_COL32(15,13,12,215),4);
                draw->AddText(V(a.x+16,b.y-size.y-10),amber,hint);
            }
        }
        if(w>160) for(int i=0;i<4;i++) {
            V corner((i&1)?b.x:a.x,(i&2)?b.y:a.y);
            draw->AddLine(corner,V(corner.x+((i&1)?-11:11),corner.y),accent);
            draw->AddLine(corner,V(corner.x,corner.y+((i&2)?-8:8)),accent);
        }
    }
    ui::End();
    nodeMonitor=monitor;
    inspector();
    monitorPanel(monitor);
    helpPanel();
}

#include "export.h"
static bool resize=true;
static LRESULT CALLBACK proc(HWND hwnd,UINT m,WPARAM w,LPARAM l) {
    if(m==WM_INPUT && flight.looking) flight.readMouse(l);
    if(m==WM_KILLFOCUS || m==WM_CANCELMODE) flight.release();
    if(m==WM_NCCALCSIZE) {
        if(IsZoomed(hwnd)) {
            MONITORINFO info={};
            info.cbSize=sizeof info;
            if(GetMonitorInfo(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST),&info))
                *reinterpret_cast<RECT*>(l)=info.rcWork;
        }
        return 0;
    }
    if(m==WM_GETMINMAXINFO) {
        reinterpret_cast<MINMAXINFO*>(l)->ptMinTrackSize={840,540};
        return 0;
    }
    if(m==WM_NCHITTEST && ui::GetCurrentContext()) return frameHit(hwnd,l);
    if(ImGui_ImplWin32_WndProcHandler(hwnd,m,w,l)) return 1;
    if(m==WM_SIZE) resize=true;
    if(m==WM_CLOSE && !confirmChange()) return 0;
    if(m==WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcA(hwnd,m,w,l);
}

int WINAPI WinMain(HINSTANCE app,HINSTANCE,LPSTR args,int show) {
    bool testHelp=__argc==2 && !strcmp(__argv[1],"--test-help");
    bool testEvents=__argc==2 && !strcmp(__argv[1],"--test-events");
    bool testCanvas=testEvents || (__argc==2 && !strcmp(__argv[1],"--test-canvas"));
    bool inspectGpu=__argc==2 && !strcmp(__argv[1],"--test-monitor");
    bool inspectShader=__argc==2 && !strcmp(__argv[1],"--test-shader");
    bool inspectPost=__argc==2 && !strcmp(__argv[1],"--test-post");
    bool wireCubes=__argc==2 && !strcmp(__argv[1],"--test-wire-cubes");
    wireframe=wireCubes || (__argc==2 && !strcmp(__argv[1],"--test-wire"));
    bool testMotion=__argc==2 && !strcmp(__argv[1],"--test-motion");
    bool testSim=__argc==2 && !strcmp(__argv[1],"--test-sim");
    bool samplesOnly=__argc==2 && !strcmp(__argv[1],"--test-samples");
    bool library=samplesOnly || (__argc==2 && !strcmp(__argv[1],"--test-library"));
    bool testOptics=__argc==2 && !strcmp(__argv[1],"--test-optics");
    bool test=testOptics || library || testSim || testMotion || testHelp || testCanvas || inspectGpu || wireframe || inspectShader || inspectPost || (__argc==2 && !strcmp(__argv[1],"--test"));
    (void)args;
    char folder[MAX_PATH]={};
    GetModuleFileNameA(nullptr,folder,MAX_PATH);
    auto slash=strrchr(folder,'\\');
    if(!slash) return 1;
    *slash=0;
    if(!SetCurrentDirectoryA(folder) || !SetCurrentDirectoryA("..")) return 1;
    CreateDirectoryA(".build-cache",nullptr);
    DWORD cacheFlags=GetFileAttributesA(".build-cache");
    if(cacheFlags!=INVALID_FILE_ATTRIBUTES && !(cacheFlags&FILE_ATTRIBUTE_HIDDEN))
        SetFileAttributesA(".build-cache",cacheFlags|FILE_ATTRIBUTE_HIDDEN);
    if(__argc==2 && !strcmp(__argv[1],"--test-edit")) {
        int result=testEdits();
        if(result) return result;
        ui::CreateContext();
        result=testGrid();
        ui::DestroyContext();
        return result;
    }
    if(!test && __argc==2 && strncmp(__argv[1],"--",2)!=0) {
        if(!load(__argv[1])) return 17;
    }
    exportSource=__argc==3 && !strcmp(__argv[1],"--compile-source");
    if(exportSource || (__argc==3 && !strcmp(__argv[1],"--compile")))
        return load(__argv[2]) && buildPlayer()?0:16;
    if(__argc==2 && !strcmp(__argv[1],"--compile-all")) {
        for(auto file:scenes) {
            if(!load(std::string("projects/")+file+".project") || !buildPlayer()) return 30;
        }
        return 0;
    }
    if(path.empty() && !openTemplate("Halo.project")) newScene();
    WNDCLASSA wc={};
    wc.hInstance=app; wc.lpszClassName="StrataEditor"; wc.lpfnWndProc=proc;
    wc.hIcon=LoadIconA(app,MAKEINTRESOURCEA(101));
    wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
    wc.style=CS_DBLCLKS;
    RegisterClassA(&wc);
    RECT bounds={0,0,1440,900};
    HWND hwnd=CreateWindowA(wc.lpszClassName,"lazyTool   /   Demo Editor",WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,CW_USEDEFAULT,bounds.right-bounds.left,bounds.bottom-bounds.top,nullptr,nullptr,app,nullptr);
    owner=hwnd;
    RAWINPUTDEVICE mouseDevice={1,2,0,hwnd};
    flight.raw=RegisterRawInputDevices(&mouseDevice,1,sizeof mouseDevice)!=FALSE;
    ID3D11Device* dev=nullptr;
    ID3D11DeviceContext* ctx=nullptr;
    IDXGISwapChain* chain=nullptr;
    ID3D11RenderTargetView* back=nullptr;
    bool movie=__argc>=2 && !strcmp(__argv[1],"--mp4");
    if(movie && __argc!=5 && __argc!=6) return 80;
    int width=exportWidths[0];
    if(movie && __argc==6) {
        width=0;
        for(int w:exportWidths) if(std::to_string(w)==__argv[5]) width=w;
        if(!width) return 80;
    }
    if(!hwnd || !startRenderer(hwnd,width,width*9/16,&dev,&ctx,&chain)) return 2;
    if(movie) return exportMp4(dev,ctx,atoi(__argv[3]),__argv[4],width);
    if(__argc==4 && (!strcmp(__argv[1],"--frames") || !strcmp(__argv[1],"--visuals"))) return exportFrames(dev,ctx,atoi(__argv[3]));
    if(testOptics) {
        std::ofstream log(".build-cache/optics.log");
        project=newGraph();
        createOp(project,1,BounceGI);
        for(int i=0;i<GGrid;i++) {
            int k=project.gpu[i].kind;
            auto list=passRoles(k);
            if(list.empty() || (k==Filter && project.gpu[i].count<0)) continue;
            if(opticalEvent(k)) {
                if(!expandOptics(i)) return 130;
                int row=definitionFor(project,i);
                if(row<0) return 131;
                for(int role:list) {
                    row+=GCols;
                    if(project.source[row].size()<100 || project.source[row]!=passDefault(k,role)) return 132;
                    project.source[row]+="\n// compile the override\n";
                }
            } else project.source[i]=passDefault(k,list.front())+"\n// compile the override\n";
        }
        if(!applyGpu(project)) {log<<gpuError;return 133;}
        auto render=[] {return preview(1,project.evaluate(1).data(),0,simulationCurve(),live);};
        previewFx(project.fx,project.duration(),1);
        for(int i=0;i<GGrid;i++) if(project.gpu[i].kind==Filter && project.gpu[i].count<0) {
            Monitor* view=monitorFrame(i,0,0,1);
            if(!render() || !view->texture) {log<<"Missing preview "<<i;return 134;}
        }
        if(!load("samples/19 Spectrum - Shared bloom.project") || !applyGpu(project)) {log<<gpuError;return 135;}
        auto expanded=installed;
        if(!togglePassStack(5) || !applyGpu(project) || installed!=expanded) return 139;
        if(!project.write(".build-cache/folded.project") || !project.read(".build-cache/folded.project") ||
           !togglePassStack(5) || !applyGpu(project) || installed!=expanded) return 140;
        if(!expandOptics(18,5) || definitionFor(project,18)==definitionFor(project,26)) return 136;
        if(!applyGpu(project)) {log<<gpuError;return 137;}
        auto last=installed;
        project.source[13]+="\nsyntax error";
        if(applyGpu(project) || gpuError.empty() || installed!=last || !render()) return 138;
        log<<"Invalid shader rejected. Previous frame graph retained.\n";
        return 0;
    }
    if(library) {
        std::ofstream log(".build-cache/library.log");
        int failed=0;
        Project copy;
        int kindsSeen[GEnd]={},paramsSeen[Output+1]={};
        for(std::string dir:{"projects/","templates/","samples/"}) {
            if(samplesOnly && dir!="samples/") continue;
            WIN32_FIND_DATAA data{};
            HANDLE files=FindFirstFileA((dir+"*.project").c_str(),&data);
            if(files==INVALID_HANDLE_VALUE) return 120;
            do {
                std::string file=dir+data.cFileName;
                gpuError.clear();
                bool ok=load(file) && applyGpu(project,true) && project.write(".build-cache/library.project") &&
                    copy.read(".build-cache/library.project") && sameDocument(project,copy);
                if(ok && dir=="samples/") {
                    std::bitset<GEnd> gpu;
                    std::bitset<Output+1> params;
                    for(int i=0;i<GSize;i++) if(!project.muted[i]) gpu.set(project.gpu[i].kind);
                    for(auto n:project.grid) if(n.enabled) params.set(n.kind);
                    for(int k=1;k<GEnd;k++) kindsSeen[k]+=gpu[k];
                    for(int k=1;k<=Output;k++) paramsSeen[k]+=params[k];
                }
                log<<(ok?"OK ":"ERROR ")<<file<<" "<<gpuError<<std::endl;
                if(!ok) ++failed;
            } while(FindNextFileA(files,&data));
            FindClose(files);
        }
        for(int k=1;k<GEnd;k++) if(kindsSeen[k]<2) {log<<"Need two GPU samples for "<<gpuNames[k]<<std::endl;++failed;}
        for(int k=1;k<=Output;k++) if(paramsSeen[k]<2) {log<<"Need two parameter samples for "<<kinds[k]<<std::endl;++failed;}
        return failed?121:0;
    }
    if(testSim) {
        struct SimCase {const char* path;int elements,first,last,parameter;};
        const SimCase cases[]={
            {"templates/Fluid 2D.project",256,2,16,0},
            {"templates/Fluid 3D.project",256,2,16,0},
            {"templates/FLIP 3D.project",512,2,16,0},
            {"templates/Grid 2D.project",960,2,16,0},
            {"templates/Smoke 3D.project",1000,2,16,0},
            {"projects/Faultline.project",505,2,89,0},
            {"projects/Confluence.project",96,2,89,2},
            {"projects/Caldera.project",320,17,67,0},
            {"projects/Orbital.project",48,2,16,0}
        };
        for(auto scene:cases) {
            const char* file=scene.path;
            Project copy;
            if(!load(file) || !applyGpu(project) || !project.write(".build-cache/simulation.project") ||
               !copy.read(".build-cache/simulation.project") || !sameDocument(project,copy)) return 112;
            int count=solverSize(live);
            if(count!=scene.elements) return 113;
            previewFx(project.fx,project.duration(),project.dofQuality);
            auto at=[](int t) {
                if(!preview(float(t),project.evaluate(float(t)).data(),0,simulationCurve(),live)) return 0u;
                return stateHash(t*90);
            };
            int first=scene.first;
            unsigned early=at(first),late=at(scene.last);
            if(!early || !late || early==late || at(first)!=early) return 114;
            int solver=0;
            while(solver<GGrid && project.gpu[solver].kind!=Pbd) ++solver;
            if(solver==GGrid) return 115;
            project.gpu[solver].arg[scene.parameter]=0;
            if(!applyGpu(project) || at(first)==early) return 116;
            if(!applyGpu(copy) || at(first)!=early) return 117;
        }
        return 0;
    }
    if(testMotion) {
        Project copy;
        for(auto name:{"FLIP 3D.project","Grid 2D.project","Smoke 3D.project","Fluid 2D.project","Fluid 3D.project","Chiaroscuro.project","Gravity.project","Filaments.project","Trails.project","Halo.project"}) {
            if(!openTemplate(name) || !path.empty() || !applyGpu(project) ||
               !project.write(".build-cache/template.project") || !copy.read(".build-cache/template.project") ||
               !sameDocument(project,copy) || !preview(0,project.evaluate(0).data(),0,simulationCurve(),live)) return 101;
        }
        GpuOp pose{};
        if(cameraAt(live,2450,&pose)!=GGrid || pose.arg[0]>=10 || pose.arg[0]<=6.65f) return 102;
        if(std::abs(project.evaluate(5.6f)[4]-1.45f)>.001f) return 103;
        cursor=2.45f;
        flight.begin(cursor,live);
        auto eye=[](const GpuOp& p) {
            return std::array<float,3>{p.aim[0]+p.arg[0]*std::sin(p.arg[1]),p.aim[1]+p.arg[2],
                                       p.aim[2]-p.arg[0]*std::cos(p.arg[1])};
        };
        auto position=eye(flight.pose);
        flight.move(230,-110,0,0,0,0);
        auto rotated=eye(flight.pose);
        for(int i=0;i<3;i++) if(std::abs(rotated[i]-position[i])>.0001f) return 141;
        flight.move(0,0,1,1,0,2);
        auto moved=eye(flight.pose);
        float squared=0;
        for(int i=0;i<3;i++) squared+=(moved[i]-position[i])*(moved[i]-position[i]);
        if(std::abs(squared-4)>.001f || !sameDocument(project,copy) ||
           !preview(cursor,project.evaluate(cursor).data(),0,simulationCurve(),flight.view())) return 142;
        flight.reset();
        if(flight.view()!=live || !sameDocument(project,copy)) return 143;
        int slot=cameraKey();
        if(slot<0 || project.gpu[slot].arg[0]!=pose.arg[0] || cameraKey()!=slot) return 104;
        recordEdit(0);
        stepHistory(-1);
        if(!sameDocument(project,copy)) return 105;
        setPoint(2400,1.7f);
        if(project.evaluate(2.4f)[4]<1.69f) return 106;
        removePoint(selectedPoint);
        if(!sameDocument(project,copy)) return 107;
        MotionKey keys[]={{0,1000,LinearKey,3},{0,0,HoldKey,1},{0,2000,SmoothKey,5}};
        if(sampleTrack(keys,3,0,500,0)!=1 || sampleTrack(keys,3,0,1500,0)!=4 ||
           sampleTrack(keys,3,0,2500,0)!=5) return 108;
        flight.begin(cursor,live);
        flight.move(0,0,0,0,1,2);
        auto captured=eye(flight.pose);
        captureView();
        if(flight.detached || gpuSelection<GGrid || eye(project.gpu[gpuSelection])!=captured) return 144;
        project=newGraph();
        project.gpu[GCols].count=1;
        project.gpu[GCols].arg[0]=0;
        project.gpu[GCols].arg[1]=1;
        project.gpu[GGrid].arg[2]=0;
        if(!applyGpu(project) || !preview(0,project.evaluate(0).data(),0,simulationCurve(),live)) return 145;
        float hit[3]{};
        if(!pickFocus(.5f,.5f,hit) || std::abs(hit[2]+1)>.05f || pickFocus(.01f,.01f,hit)) return 146;
        if(!openTemplate("Halo.project")) return 109;
    } else if(test) {
        Project fresh=newGraph(),other;
        for(int mode=0;mode<3;mode++) {
            fresh.dofQuality=mode;
            if(!fresh.write(".build-cache/dof.project") || !other.read(".build-cache/dof.project") ||
               !sameDocument(fresh,other)) return 111;
        }
        if(!load("projects/Flux.project") || !applyGpu(project) ||
           !project.write(".build-cache/test-flux.project") || !other.read(".build-cache/test-flux.project") ||
           !std::equal(project.resource,project.resource+GSize,other.resource) ||
           !applyGpu(other)) return 31;
        for(float t:{1.f,1.016f,1.016f,.5f,3.f})
            if(!preview(t,other.evaluate(t).data(),0,nullptr,live)) return 32;
        if(!applyGpu(fresh) || !fresh.write(".build-cache/new.project") || !other.read(".build-cache/new.project") ||
           !applyGpu(other) || !preview(1,other.evaluate(1).data(),0,nullptr,live) ||
           !load("projects/Vesper.project") || !applyGpu(project)) return 18;
        fresh.source[0]="return missingSymbol;";
        if(applyGpu(fresh) || gpuError.find("A1")==std::string::npos) return 19;
        fresh.gpu[GCols].kind=GEmpty;
        if(applyGpu(fresh) || gpuError.empty()) return 20;
        if(!project.write(".build-cache/test-gpu.project") || !other.read(".build-cache/test-gpu.project") ||
           !applyGpu(other) || other.source[3*GCols]!=project.source[3*GCols]) return 21;
        if(!load("projects/Orbital.project") || !hasPbd(project.gpu) || !applyGpu(project) ||
           !project.write(".build-cache/test-pbd.project") || !other.read(".build-cache/test-pbd.project") ||
           !applyGpu(other)) return 22;
        auto sample=[](float t) {
            if(!preview(t,project.evaluate(t).data(),0,simulationCurve(),live)) return 0u;
            return stateHash(int(t*90));
        };
        previewFx(project.fx,project.duration(),project.dofQuality);
        if(project.gpu[16].count!=48 || project.source[16].find("sampleBody(id)")==std::string::npos ||
           project.source[0].find("sphere(uv)")==std::string::npos) return 110;
        unsigned first=sample(4);
        if(!first || !sample(22) || sample(4)!=first) return 23;
        float old=project.gpu[gpuSelection].arg[0];
        project.gpu[gpuSelection].arg[0]=old==0?1.f:0.f;
        if(!applyGpu(project) || sample(4)==first) return 24;
        project.gpu[gpuSelection].arg[0]=old;
        if(!applyGpu(project) || sample(4)!=first) return 25;
        if(!load("projects/Chamber.project") || !applyGpu(project)) return 26;
        project.fx[29]=.37f;
        if(!project.write(".build-cache/test-chamber.project") || !other.read(".build-cache/test-chamber.project") ||
            other.fx[29]!=project.fx[29] || other.fx[16]!=project.fx[16] || !applyGpu(other)) return 26;
        previewFx(project.fx,project.duration(),project.dofQuality);
        unsigned hit=sample(3);
        if(!hit || !sample(19) || sample(3)!=hit) return 27;
        if(wireframe) {
            previewWire(wireOpacity);
            if(sample(3)!=hit) return 28;
            previewWire(0);
            if(sample(3)!=hit) return 29;
            if(wireCubes && !load("projects/Strata.project")) return 30;
        }
        cursor=wireframe?2.45f:3.88f;selectCell(GCols+1);shaderOpen=inspectShader;if(inspectPost) for(int i=0;i<GGrid;i++) if(project.gpu[i].kind==FxBloom) {selectCell(i);break;}
        if(testHelp) {
            if(!load("projects/Prisma.project") || !applyGpu(project) ||
                project.lengthMs!=90000 || !project.write(".build-cache/prisma-test.project") ||
                !other.read(".build-cache/prisma-test.project") || !sameDocument(project,other)) return 87;
            openNavigationHelp();cursor=65;selectCell(12);
        }
        if(testCanvas) {
            if(!load("projects/Flux.project") || !applyGpu(project)) return 60;
            selectCell(4*GCols+2);
            if(testEvents) {
                if(!load("projects/FluxEvents.project") || !applyGpu(project)) return 64;
                if(live[0].kind || live[8].kind || live[16].kind || live[24].kind) return 65;
                for(int call:{9,10}) if(live[call].kind!=Surface || live[call+8].kind!=Material ||
                    live[call+16].kind!=Indirect || eventMap.last[call]!=call+16) return 66;
                if(!project.write(".build-cache/events.project") || !other.read(".build-cache/events.project")
                    || !sameGpu(project,other)) return 67;
                other.muted[9]=true;
                // B6 relies on the surface set by B2. A failed edit must preserve the live graph.
                if(applyGpu(other) || gpuError.empty() || live[9].kind!=Surface) return 68;
                other=project;other.muted[10]=true;
                if(!applyGpu(other) || live[10].kind || live[25].kind!=Indirect) return 69;
                other=project;createOp(other,17,Surface);
                if(applyGpu(other)) return 70;
                other=project;createOp(other,16,EventCall);
                if(applyGpu(other)) return 71;
                // Two operations per iteration: (x + index + 1) * 2.
                other=Project{};
                createOp(other,0,EventDef);createOp(other,8,Modify);createOp(other,16,Modify);
                createOp(other,1,Feedback);createOp(other,9,EventCall);createOp(other,25,Modify);
                other.source[1]="if(reset) item=(Item)0;";
                other.source[8]="item.size+=loopIndex+1;";
                other.source[16]="item.size*=2;";
                other.source[25]="return item;";
                other.gpu[9].count=3;other.gpu[9].aim[0]=1;
                if(!applyGpu(other)) return 95;
                auto result=[&](float t,float expected) {
                    for(int j=0;j<80;j++) {
                        auto m=monitorFrame(25,0,0,!j);
                        if(!preview(t,other.evaluate(t).data(),0,nullptr,live)) return false;
                        if(m->rows) return m->data[0][3]==expected;
                        ctx->Flush();Sleep(2);
                    }
                    return false;
                };
                if(!result(0,22) || !result(0,22) || !result(.02f,198) || !result(0,22)) return 96;
                other.gpu[8].kind=Generate;
                if(applyGpu(other)) return 97;
                if(!applyGpu(project)) return 72;
                selectCell(10);
            }
        }
        if(inspectGpu) {
            if(!load("projects/Flux.project") || !applyGpu(project)) return 53;
            auto capture=[&](int slot,int first,bool reset) -> Monitor* {
                auto m=monitorFrame(slot,first,1,reset);
                if(!preview(1,project.evaluate(1).data(),0,nullptr,live)) return nullptr;
                ctx->Flush();
                return m;
            };
            auto m=capture(0,0,true);
            if(!m || !m->texture || m->width!=512 || m->height!=512) return 54;
            for(int slot:{3*GCols,3*GCols+1,5*GCols+2}) {
                m=capture(slot,0,false);
                if(!m || !m->texture || m->width!=1280 || m->height!=720) return 61;
            }
            m=capture(4*GCols+2,0,false);
            if(!m || !m->texture || m->width!=1280 || m->height!=720) return 55;
            for(int i=0;i<100;i++) {
                m=capture(GCols,64,false);
                if(!m || m->count!=24576 || m->readError || m->failed) return 56;
                if(m->rows && m->samples) break;
                Sleep(2);
            }
            if(m->rows!=PageItems || m->first!=64 || !m->samples || m->ms[GCols]<0 || m->ms[GGrid]<0) return 57;
            if(!std::isfinite(m->data[0][7]) || std::abs(m->data[0][7]-(.78539816f+.19f))>.001f) return 58;
            monitorOpen=true;selectCell(GCols);
        }
    }
    IMGUI_CHECKVERSION();
    ui::CreateContext();
    auto& io=ui::GetIO();
    io.ConfigFlags|=ImGuiConfigFlags_DockingEnable;
    io.ConfigWindowsMoveFromTitleBarOnly=true;
    io.IniFilename=test?nullptr:".build-cache/console-layout.ini";
    if(GetFileAttributesA("C:/Windows/Fonts/consola.ttf")!=INVALID_FILE_ATTRIBUTES)
        mono=io.Fonts->AddFontFromFileTTF("C:/Windows/Fonts/consola.ttf",15);
    consoleStyle();
    if(!loadBrand(dev) && test) return 94;
    if(!ImGui_ImplWin32_Init(hwnd) || !ImGui_ImplDX11_Init(dev,ctx)) return 3;
    if(!test) ShowWindow(hwnd,show==SW_SHOWNORMAL?SW_MAXIMIZE:show);
    int frames=0;
    for(;;) {
        MSG msg;
        while(PeekMessageA(&msg,nullptr,0,0,PM_REMOVE)) {
            if(msg.message==WM_QUIT) goto done;
            TranslateMessage(&msg);DispatchMessageA(&msg);
        }
        if(IsIconic(hwnd)) {Sleep(40);continue;}
        if(resize) {
            ctx->OMSetRenderTargets(0,nullptr,nullptr);
            if(back) {back->Release();back=nullptr;}
            if(FAILED(chain->ResizeBuffers(0,0,0,DXGI_FORMAT_UNKNOWN,0))) return 4;
            ID3D11Texture2D* tex=nullptr;
            if(FAILED(chain->GetBuffer(0,IID_PPV_ARGS(&tex))) || FAILED(dev->CreateRenderTargetView(tex,nullptr,&back))) return 5;
            tex->Release();resize=false;
        }
        ImGui_ImplDX11_NewFrame();ImGui_ImplWin32_NewFrame();ui::NewFrame();
        if(!test) bridge::poll(dev,ctx);
        panels();
        if(testCanvas && frames>=3) {
            if(!nodeMonitor || !nodeMonitor->texture) return 62;
            auto hit=[&](int x,int y) {
                POINT point={x,y};
                ClientToScreen(hwnd,&point);
                return frameHit(hwnd,MAKELPARAM(point.x,point.y));
            };
            if(hit(20,12)!=HTCAPTION || hit(1420,12)!=HTCLIENT || hit(2,2)!=HTTOPLEFT) return 63;
        }
        recordEdit(ui::GetActiveID());
        ui::Render();
        const float black[4]={};
        ctx->OMSetRenderTargets(1,&back,nullptr);
        ctx->ClearRenderTargetView(back,black);
        ImGui_ImplDX11_RenderDrawData(ui::GetDrawData());
        if(inspectGpu && !monitorPopulated) {
            if(frames>=120) return 59;
            ctx->Flush();
            Sleep(2);
        }
        if(test && ++frames>=4 && (!inspectGpu || monitorPopulated)) {
            ID3D11Texture2D *tex,*staging;
            if(FAILED(chain->GetBuffer(0,IID_PPV_ARGS(&tex)))) return 6;
            D3D11_TEXTURE2D_DESC desc;
            tex->GetDesc(&desc);
            desc.Usage=D3D11_USAGE_STAGING;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
            desc.BindFlags=desc.MiscFlags=0;
            if(FAILED(dev->CreateTexture2D(&desc,nullptr,&staging))) return 7;
            ctx->CopyResource(staging,tex);
            D3D11_MAPPED_SUBRESOURCE map;
            if(FAILED(ctx->Map(staging,0,D3D11_MAP_READ,0,&map))) return 8;
            std::ofstream out(".build-cache/editor.raw",std::ios::binary);
            for(unsigned y=0;y<desc.Height;y++) out.write(static_cast<char*>(map.pData)+y*map.RowPitch,desc.Width*4);
            ctx->Unmap(staging,0);staging->Release();tex->Release();
            if(!out) return 9;
            if(!project.read("src/examples/example.project") || project.evaluate(7)[2]<=1) return 12;
            project.grid[5].amount=2;
            Project copy;
            if(!project.write(".build-cache/test.project") || !copy.read(".build-cache/test.project") ||
               copy.evaluate(7)[2]!=3 || copy.evaluate(17.4f)[2]<2.99f || copy.evaluate(10)[2]!=1) return 10;
            break;
        }
        if(FAILED(chain->Present(1,0))) return 11;
    }
done:
    ImGui_ImplDX11_Shutdown();ImGui_ImplWin32_Shutdown();ui::DestroyContext();
    return 0;
}

