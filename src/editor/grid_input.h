#pragma once
// One gesture owns the selection until release. Do not edit the project in the cell loop.
struct GridGesture {
    int cell=-1,frame=-1;
    unsigned doc=0;
    bool gpu=false,range=false,ctrl=false,shift=false,drag=false;
    CellMask before;
    Block block;
};
static GridGesture mouseGrid;
static void gridPress(int i,bool ghost=false) {
    auto& g=mouseGrid;
    if(ui::IsItemClicked(1)) {
        if(!selection()[i] || !gridActive()) pick(i);
        else focusCell()=i;
    }
    if(!ui::IsItemClicked()) return;
    g=GridGesture{};
    g.cell=i;g.gpu=gpuPage;g.doc=documentId;g.frame=ui::GetFrameCount();
    g.ctrl=ui::GetIO().KeyCtrl;g.shift=ui::GetIO().KeyShift;
    g.range=!occupied(project,i) && !ghost;
    g.before=selection();
    if(g.shift) extendSelection(i,true,g.ctrl);
    else if(!gridActive() || (!selection()[i] && !g.ctrl)) pick(i);
    // Keep an existing group intact until it is clear whether this is a click or a drag.
}
static void finishGridInput(V origin,float dx,float dy,float w,float h) {
    auto& g=mouseGrid;
    if(g.cell<0) return;
    int frame=ui::GetFrameCount();
    if(g.gpu!=gpuPage || g.doc!=documentId || frame>g.frame+1 ||
       ui::IsKeyPressed(ImGuiKey_Escape,false) || ui::GetIO().AppFocusLost) {g.cell=-1;return;}
    g.frame=frame;
    int cols=stride(),height=capacity()/cols;
    auto mouse=ui::GetMousePos();
    bool released=ui::IsMouseReleased(0);
    if(!released && !ui::IsMouseDown(0)) {g.cell=-1;return;}
    if(!g.drag && ui::IsMouseDragPastThreshold(0)) {
        g.drag=true;
        if(!g.shift && !selection()[g.cell]) pick(g.cell);
        if(g.range && !g.shift) gridAnchor()=g.cell;
        if(!g.range) g.block=snapshot();
    }
    if(!g.drag) {
        if(released) {
            if(!g.shift) extendSelection(g.cell,false,g.ctrl);
            g.cell=-1;
        }
        return;
    }
    auto d=ui::GetWindowDrawList();
    V lo=d->GetClipRectMin(),hi=d->GetClipRectMax();
    if(!ui::IsMousePosValid(&mouse)) {g.cell=-1;return;}
    int x=int(std::floor((mouse.x-origin.x)/dx)),y=int(std::floor((mouse.y-origin.y)/dy));
    bool inside=mouse.x>=lo.x && mouse.x<hi.x && mouse.y>=lo.y && mouse.y<hi.y;
    if(inside && !released) {
        float speed=ui::GetIO().DeltaTime*360;
        if(mouse.y<lo.y+12) ui::SetScrollY(ui::GetScrollY()-speed);
        if(mouse.y>hi.y-12) ui::SetScrollY(ui::GetScrollY()+speed);
        if(mouse.x<lo.x+12) ui::SetScrollX(ui::GetScrollX()-speed);
        if(mouse.x>hi.x-12) ui::SetScrollX(ui::GetScrollX()+speed);
    }
    if(g.range) {
        if(g.ctrl) selection()=g.before;
        extendSelection(std::clamp(x,0,cols-1)+cols*std::clamp(y,0,height-1),true,g.ctrl);
    } else if(inside && x>=0 && y>=0 && x<cols && y<height && !g.block.empty()) {
        int mx=x-g.cell%cols,my=y-g.cell/cols;
        bool moving=!ui::GetIO().KeyCtrl;
        Project next;
        auto plan=planBlock(g.block,mx,my,moving,next);
        for(auto& cell:g.block.cells) {
            V a(origin.x+(cell.index%cols+mx)*dx,origin.y+(cell.index/cols+my)*dy);
            V b(a.x+w,a.y+h);
            d->AddRectFilled(a,b,plan.error?IM_COL32(232,57,38,100):IM_COL32(255,178,70,88));
            d->AddRect(a,b,plan.error?red:paper,0.f,2.f,0);
        }
        if(!released) ui::SetTooltip("%s   %d",plan.error?plan.error:!moving?"Copy":plan.swap>=0?"Swap":"Move",int(g.block.cells.size()));
        else if(plan.error) status=plan.error;
        else if(mx || my) {
            int focus=g.cell;
            if(gpuPage && !project.gpu[focus].kind && layoutMap.call[focus]>=0) focus=layoutMap.call[focus];
            transfer(g.block,mx,my,moving,focus);
        }
    }
    if(released) g.cell=-1;
}
