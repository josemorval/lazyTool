#pragma once
#include "monitor.h"
static bool monitorOpen=false,profileGpu=true;
static bool monitorPopulated=false;
static ULONGLONG profileUntil=0;
static int firstItem=0,monitorSlot=-1;
static Monitor* beginMonitor() {
    static unsigned generation=0;
    bool changed=generation!=monitorGeneration;
    generation=monitorGeneration;
    static int lastSlot=-1;
    bool inlineView=nodePreview && gpuPage && clip<0 && gpuError.empty();
    int slot=(monitorOpen || inlineView) && gpuSelection<GGrid?gpuSelection:-1;
    if(slot>=0 && project.gpu[slot].kind==EventCall) slot=eventMap.last[slot];
    monitorSlot=slot;
    if(!monitorOpen || slot!=lastSlot || changed) firstItem=0;
    lastSlot=slot;
    return monitorFrame(slot,firstItem,(monitorOpen && profileGpu) || GetTickCount64()<profileUntil,changed);
}
static void itemView(const Monitor& m) {
    ui::Text("%d items   /   32 B each   /   %.2f KiB",m.count,m.count/32.f);
    if(live[monitorSlot].kind==Indirect) ui::TextDisabled("Input before compaction");
    if(m.readError) {ui::TextUnformatted("Buffer readback unavailable");return;}
    int page=firstItem/PageItems+1;
    ui::SetNextItemWidth(210);
    if(ui::SliderInt("Page",&page,1,(m.count+PageItems-1)/PageItems,"%d",ImGuiSliderFlags_AlwaysClamp))
        firstItem=(page-1)*PageItems;
    if(!m.rows || m.first!=firstItem) {
        auto pos=ui::GetCursorScreenPos();
        ui::Dummy(V(0,225));
        ui::GetWindowDrawList()->AddText(pos,dim,"Reading GPU buffer...");
        return;
    }
    if(ui::BeginTable("items",9,ImGuiTableFlags_RowBg|ImGuiTableFlags_ScrollY|ImGuiTableFlags_ScrollX|
        ImGuiTableFlags_SizingFixedFit,V(0,225))) {
        ui::TableSetupScrollFreeze(1,1);
        for(auto name:{"ID","X","Y","Z","Size","R","G","B","Angle"}) ui::TableSetupColumn(name,0,70);
        ui::TableHeadersRow();
        ImGuiListClipper visible;
        visible.Begin(m.rows);
        while(visible.Step()) for(int i=visible.DisplayStart;i<visible.DisplayEnd;i++) {
            ui::TableNextRow();ui::TableNextColumn();ui::TextColored(rgb(amber),"%d",m.first+i);
            for(float f:m.data[i]) {ui::TableNextColumn();ui::Text("%.5g",f);}
        }
        ui::EndTable();
    }
}
static void gpuTimes(const Monitor& m) {
    if(m.failed) {ui::TextDisabled("GPU timestamps unavailable");return;}
    if(!m.samples) {ui::TextDisabled("Waiting for GPU timestamps...");return;}
    float total=0,peak=.00001f;
    for(float ms:m.ms) if(ms>=0) {total+=ms;peak=std::max(peak,ms);}
    ui::TextColored(rgb(cyan),"Measured passes   %.3f ms",total);
    ui::SameLine();ui::TextDisabled("Sample %d",m.samples);
    if(ui::BeginTable("times",3,ImGuiTableFlags_RowBg|ImGuiTableFlags_ScrollY,V(0,std::max(130.f,ui::GetContentRegionAvail().y)))) {
        ui::TableSetupColumn("Pass",ImGuiTableColumnFlags_WidthFixed,175);
        ui::TableSetupColumn("GPU ms",ImGuiTableColumnFlags_WidthFixed,78);
        ui::TableSetupColumn("Relative to slowest",ImGuiTableColumnFlags_WidthStretch);
        ui::TableSetupScrollFreeze(0,1);ui::TableHeadersRow();
        for(int i=0;i<ProfileSlots;i++) if(m.ms[i]>=0) {
            ui::TableNextRow();ui::TableNextColumn();
            if(i==GGrid) ui::TextUnformatted("Post FX");
            else {
                std::string label=cellName(i)+"   "+(project.stage[i].empty()?gpuNames[live[i].kind]:project.stage[i]);
                if(ui::Selectable(label.c_str(),i==gpuSelection)) {
                    gpuPage=true;selectCell(i);
                }
            }
            ui::TableNextColumn();ui::Text("%.3f",m.ms[i]);
            ui::TableNextColumn();
            ui::PushStyleColor(ImGuiCol_PlotHistogram,m.ms[i]==peak?accent:cyan);
            ui::ProgressBar(m.ms[i]/peak,V(-1,10),"");
            ui::PopStyleColor();
        }
        ui::EndTable();
    }
}
static void monitorPanel(const Monitor* m) {
    monitorPopulated=false;
    if(!monitorOpen) return;
    auto* viewport=ui::GetMainViewport();
    ui::SetNextWindowPos(V(viewport->WorkPos.x+viewport->WorkSize.x-16,viewport->WorkPos.y+36),
                         ImGuiCond_FirstUseEver,V(1,0));
    ui::SetNextWindowSize(V(735,620),ImGuiCond_FirstUseEver);
    if(ui::Begin("GPU Monitor",&monitorOpen)) {
        if(!m) ui::TextWrapped("Open a GPU project with a visible viewport and a valid graph.");
        else {
            if(!gpuError.empty()) ui::TextColored(rgb(amber),"Showing last valid graph");
            if(monitorSlot>=0) {
                ui::TextColored(rgb(amber),"%s   /   %s",cellName(monitorSlot).c_str(),gpuNames[live[monitorSlot].kind]);
                if(m->texture) {
                    ui::Text("%d x %d   /   RGBA16F",m->width,m->height);
                    float w=std::min(ui::GetContentRegionAvail().x,260.f*m->width/m->height);
                    ui::Image((ImTextureID)(uintptr_t)m->texture,V(w,w*m->height/m->width));
                }
                if(m->count) itemView(*m);
                else if(!m->texture) ui::TextDisabled("No direct output for this node.");
            }
            ui::Separator();
            ui::Checkbox("GPU timings",&profileGpu);
            if(profileGpu) gpuTimes(*m);
            monitorPopulated=m->rows && m->samples;
        }
    }
    ui::End();
}
