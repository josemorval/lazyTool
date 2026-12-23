#pragma once
#include "notes.h"
static_assert(IM_ARRAYSIZE(notes)==GEnd+6);
static std::string helpName(int i) {
    if(i<GEnd) return std::string("GPU / ")+gpuNames[i];
    if(i<GEnd+6) return std::string("Params / ")+kinds[i-GEnd];
    return std::string("Post FX / ")+fxNames[i-GEnd-6];
}
static bool navigationTopic=false,focusHelp=false;
static void openNavigationHelp() {
    helpOpen=navigationTopic=focusHelp=true;
}
static void navigationGuide() {
    ui::TextWrapped("Navigate inside the viewport. Moving pauses playback and opens a free view. Your camera keys stay unchanged until you capture the view.");
    auto section=[](const char* title) {
        ui::Spacing();ui::TextColored(rgb(amber),"%s",title);
    };
    auto row=[](const char* keys,const char* action) {
        ui::TableNextRow();ui::TableNextColumn();ui::TextWrapped("%s",keys);
        ui::TableNextColumn();ui::TextWrapped("%s",action);
    };
    section("FLY   /   HOLD RIGHT MOUSE");
    if(ui::BeginTable("##fly",2,ImGuiTableFlags_RowBg)) {
        row("Move mouse","Look around from the current position.");
        row("W / S","Move forward / backward.");
        row("A / D","Strafe left / right.");
        row("Q / E","Move down / up vertically.");
        row("Shift","Fly at 4x speed while held.");
        row("Scroll wheel","Adjust flight speed in units per second.");
        ui::EndTable();
    }
    ui::TextWrapped("Release the right button to keep the view and use the pointer.");
    section("ORBIT AND FRAME");
    if(ui::BeginTable("##orbit",2,ImGuiTableFlags_RowBg)) {
        row("F or double-click","Point at a visible surface to center it and set the orbit pivot.");
        row("Left drag","Orbit at a fixed distance.");
        row("Middle drag or Alt + right drag","Pan parallel to the screen.");
        row("Scroll wheel","Move toward or away from the pivot. Hold Shift for larger steps.");
        ui::EndTable();
    }
    section("SAVE OR RETURN");
    if(ui::BeginTable("##capture",2,ImGuiTableFlags_RowBg)) {
        row("Key view","Save the free view at the playhead. Replaces the pose of an existing key at that time.");
        row("Esc or Back to shot","Discard the free view and return to the animated camera.");
        row("+ Camera","Capture the interpolated shot when outside free view.");
        ui::EndTable();
    }
    section("TRY THIS");
    ui::TextWrapped("Point at an object, press F, then drag left to orbit. Scroll closer. Use Key view in Timeline to keep the framing or Esc to return.");
}
static void helpPanel() {
    if(!helpOpen) return;
    auto vp=ui::GetMainViewport();
    float width=std::clamp(vp->Size.x*.27f,350.f,410.f);
    ui::SetNextWindowSize(V(width,326),ImGuiCond_FirstUseEver);
    ui::SetNextWindowPos(V(vp->Pos.x+5,vp->Pos.y+std::max(80.f,vp->Size.y-540)),ImGuiCond_FirstUseEver);
    if(focusHelp) {ui::SetNextWindowFocus();ui::SetNextWindowCollapsed(false);focusHelp=false;}
    if(ui::Begin("Node help  [F1]",&helpOpen)) {
        if(keyButton("Nodes",!navigationTopic)) navigationTopic=false;
        ui::SameLine();
        if(keyButton("Navigation",navigationTopic)) navigationTopic=true;
        ui::Separator();
        if(navigationTopic) {
            if(ui::BeginChild("##navGuide",V(0,0))) navigationGuide();
            ui::EndChild();
            ui::End();return;
        }
        static int manual=-1;
        int kind=project.gpu[gpuSelection].kind;
        if(!kind && gpuSelection<GGrid && gpuReady && !needsApply && gpuError.empty() && eventMap.call[gpuSelection]>=0)
            kind=live[gpuSelection].kind;
        int current=clip>=0?GEnd+int(Event):gpuPage?kind:GEnd+project.grid[selected].kind;
        int id=manual<0?current:manual;
        if(keyButton("Follow selection",manual<0)) manual=-1;
        ui::SameLine();ui::TextDisabled("F1  Toggle help");
        ui::SetNextItemWidth(-1);
        if(ui::BeginCombo("##topics",helpName(id).c_str(),ImGuiComboFlags_HeightLarge)) {
            int topic=operatorMenu(id,true);
            if(topic>=0) manual=topic;
            ui::Separator();
            if(ui::BeginMenu("Params")) {
                for(int j=0;j<6;j++) if(ui::MenuItem(kinds[j],nullptr,id==GEnd+j)) manual=GEnd+j;
                ui::EndMenu();
            }
            ui::EndCombo();
        }
        const auto& n=notes[id];
        ui::Spacing();ui::TextColored(rgb(amber),"WHAT IT DOES");ui::TextWrapped("%s",n.what);
        ui::Spacing();ui::TextColored(rgb(amber),"HOW TO USE IT");ui::TextWrapped("%s",n.needs);
        ui::Spacing();ui::TextColored(rgb(amber),"TRY THIS");ui::TextWrapped("%s",n.example);
    }
    ui::End();
}
