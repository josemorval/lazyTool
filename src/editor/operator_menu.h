#pragma once
#include "notes.h"

// Keep the display order independent from the numeric IDs stored in projects.
struct OperatorGroup {
    const char* title;
    int members[5];
};
static constexpr OperatorGroup operatorGroups[]={
    {"Geometry",          {Surface,Generate,Modify,Ribbon}},
    {"Rendering",         {Material,Draw,Indirect,Backdrop}},
    {"Images & filters",  {Texture,Canvas,Snapshot,Filter}},
    {"Lighting",          {Directional,Spotlight,BounceGI,Volume}},
    {"Simulation",        {Pbd,Feedback,Particles}},
    {"Compute & buffers", {Dispatch,Store,Recall,LoadBuffer}},
    {"Events & code",     {EventDef,EventCall,SharedCode}},
    {"Post / optical", {FxFocus,FxBloom,FxLens,FxShutter,FxFringe}},
    {"Post / color", {FxScene,FxTone,FxFilm,FxFinish,FxOutput}},
    {"Layout", {LayoutFrame}},
};
static_assert([] {
    int seen[GEnd]={};
    for(auto& group:operatorGroups)
        for(int k:group.members) if(k) ++seen[k];
    for(int k=1;k<GEnd;k++) if(seen[k]!=(k!=Camera && *gpuNames[k])) return false;
    return true;
}(), "Group every grid operator exactly once");

static int operatorMenu(int current,bool help=false) {
    int choice=-1;
    for(auto& group:operatorGroups) {
        if(!ui::BeginMenu(group.title)) continue;
        for(int k:group.members) if(k) {
            if(ui::MenuItem(gpuNames[k],nullptr,current==k)) choice=k;
            ui::SetItemTooltip("%s",notes[k].what);
        }
        ui::EndMenu();
    }
    if(help) {
        ui::Separator();
        if(ui::MenuItem("Camera",nullptr,current==Camera)) choice=Camera;
        if(ui::MenuItem("Empty cell",nullptr,current==GEmpty)) choice=GEmpty;
    }
    return choice;
}
