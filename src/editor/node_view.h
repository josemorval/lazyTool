#pragma once
#include "monitor.h"
static Monitor* nodeMonitor=nullptr;
static bool nodePreview=true;

static void nodeView(int slot,int kind) {
    if(slot>=GGrid || kind==GEmpty || project.muted[slot]) return;
    if(kind==Surface || kind==Material || kind==SharedCode || kind==Pbd) {
        ui::TextDisabled("Select a draw pass to see the result.");
        return;
    }
    ui::Checkbox("Node preview",&nodePreview);
    if(!nodePreview) return;
    auto m=nodeMonitor;
    if(!gpuError.empty() || (live[slot].kind!=kind && !(kind==Filter && project.gpu[slot].count<0) && !(kind==EventCall && opticalEvent(live[slot].kind)))) {
        ui::TextDisabled("Waiting for a valid graph");return;
    }
    if(!m) {ui::TextDisabled("Viewport unavailable");return;}
    float w=std::max(1.f,ui::GetContentRegionAvail().x);
    if(m->texture) {
        bool direct=kind==Canvas || kind==Texture;
        ui::TextColored(rgb(amber),"%s  %d x %d",direct?"Texture":"Scene so far",m->width,m->height);
        w=std::min(w,184.f*m->width/m->height);
        ui::Image((ImTextureID)(uintptr_t)m->texture,V(w,w*m->height/m->width));
        if(ui::IsItemHovered()) {
            ui::BeginTooltip();
            float big=std::min(640.f,430.f*m->width/m->height);
            ui::Image((ImTextureID)(uintptr_t)m->texture,V(big,big*m->height/m->width));
            ui::EndTooltip();
        }
    } else if(m->count) {
        static int plane=0;
        if(ui::SmallButton(plane==0?"XY":plane==1?"XZ":"YZ")) plane=(plane+1)%3;
        ui::SetItemTooltip("Switch projection");
        ui::SameLine();
        if(m->readError || !m->rows) ui::TextDisabled("%d items",m->count);
        else ui::TextDisabled("%d-%d / %d",m->first,m->first+m->rows-1,m->count);
        int x=plane==2?1:0,y=plane==0?1:2;
        float h=std::min(155.f,w*.6f),scale=.001f;
        for(int j=0;j<m->rows && !m->readError;j++) {
            auto p=m->data[j];
            if(std::isfinite(p[x]) && std::isfinite(p[y]))
                scale=std::max({scale,std::abs(p[x]),std::abs(p[y])});
        }
        ui::Dummy(V(w,h));
        V a=ui::GetItemRectMin(),b=ui::GetItemRectMax(),c(a.x+w*.5f,a.y+h*.5f);
        auto d=ui::GetWindowDrawList();
        d->AddRectFilled(a,b,ink,5);
        d->AddLine(V(c.x,a.y),V(c.x,b.y),graphite);
        d->AddLine(V(a.x,c.y),V(b.x,c.y),graphite);
        // Keep exactly the same footprint during an asynchronous GPU read.
        if(m->readError || !m->rows)
            d->AddText(V(a.x+6,a.y+6),dim,m->readError?"Readback unavailable":"Reading GPU buffer...");
        float factor=.44f*h/scale;
        float best=64;
        int nearItem=-1;
        V mouse=ui::GetMousePos();
        for(int j=0;j<m->rows && !m->readError;j++) {
            auto p=m->data[j];
            if(!std::isfinite(p[x]) || !std::isfinite(p[y])) continue;
            V pt(c.x+p[x]*factor,c.y-p[y]*factor);
            d->AddCircleFilled(pt,m->rows>256?1.35f:2.4f,amber);
            float dx=mouse.x-pt.x,dy=mouse.y-pt.y,r=dx*dx+dy*dy;
            if(r<best) {best=r;nearItem=j;}
        }
        if(ui::IsItemHovered() && nearItem>=0) {
            auto p=m->data[nearItem];
            ui::SetTooltip("#%d   XYZ %.3g  %.3g  %.3g   Size %.3g",m->first+nearItem,p[0],p[1],p[2],p[3]);
        }
    } else ui::TextDisabled("No output available");
    ui::Separator();
}
