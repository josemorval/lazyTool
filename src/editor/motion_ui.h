#pragma once
static bool curveView=true;
static int curvePort=4,selectedPoint=-1;
static int cameraKey() {
    int ms=std::min(project.lengthMs-1,int(cursor*1000+.5f));
    int slot=-1;
    GpuOp ops[GSize]{},pose{};
    for(int i=GGrid;i<GSize;i++) {
        if(!project.gpu[i].kind) {if(slot<0) slot=i;continue;}
        if(project.gpu[i].count==ms) {
            chooseShot(i);playing=false;cursor=ms*.001f;
            if(project.muted[i]) {project.muted[i]=false;editGpu();}
            return i;
        }
        if(!project.muted[i]) ops[i]=project.gpu[i];
    }
    if(slot<0) {status="Camera track full";return -1;}
    createOp(project,slot,Camera);
    int prev=cameraAt(ops,float(ms),&pose);
    if(prev>=0) project.gpu[slot]=pose;
    auto& key=project.gpu[slot];
    key.count=ms;
    if(prev<0) key.ease=SmoothKey;
    chooseShot(slot);playing=false;cursor=ms*.001f;editGpu();
    return slot;
}
static void captureView() {
    bool saveFlight=flight.detached;
    int slot=cameraKey();
    if(slot<0 || !saveFlight) return;
    auto& shot=project.gpu[slot];
    std::copy_n(flight.pose.arg,4,shot.arg);
    std::copy_n(flight.pose.aim,4,shot.aim);
    flight.reset();editGpu();
}
extern "C" int pickFocus(float,float,float*);
static void focusUnderCursor() {
    auto& io=ui::GetIO();
    if(!ui::IsItemHovered() || flight.looking || io.WantTextInput ||
       !(ui::IsMouseDoubleClicked(0) || ui::IsKeyPressed(ImGuiKey_F,false))) return;
    V a=ui::GetItemRectMin(),b=ui::GetItemRectMax();
    float point[3];
    if(!pickFocus((io.MousePos.x-a.x)/(b.x-a.x),(io.MousePos.y-a.y)/(b.y-a.y),point)) {
        status="No surface under cursor";return;
    }
    flight.begin(cursor,live);
    playing=false;
    auto& p=flight.pose;
    float x=p.aim[0]+p.arg[0]*std::sin(p.arg[1])-point[0];
    float y=p.aim[1]+p.arg[2]-point[1];
    float z=p.aim[2]-p.arg[0]*std::cos(p.arg[1])-point[2];
    float radius=std::hypot(x,z);
    if(radius<.1f) return;
    p.arg[0]=radius;p.arg[2]=y;
    p.arg[1]+=std::remainder(std::atan2(x,-z)-p.arg[1],6.2831853f);
    std::copy_n(point,3,p.aim);p.aim[3]=0;
}
static void viewportCamera() {
    flyViewport();
    auto& io=ui::GetIO();
    if(flight.looking || io.WantTextInput || (!ui::IsItemHovered() && !ui::IsItemActive())) return;
    ui::SetItemKeyOwner(ImGuiKey_MouseWheelY);
    bool orbit=ui::IsItemActive() && ui::IsMouseDragging(0);
    bool pan=ui::IsItemActive() && (ui::IsMouseDragging(2) || (io.KeyAlt && ui::IsMouseDragging(1)));
    if(!orbit && !pan && !io.MouseWheel) return;
    flight.begin(cursor,live);
    playing=false;
    auto& p=flight.pose;
    float* v=p.arg;
    float distance=std::hypot(v[0],v[2]);
    if(orbit) {
        float limit=std::acos(std::min(1.f,.1001f/distance));
        float angle=std::clamp(std::atan2(v[2],v[0])+io.MouseDelta.y*.005f,-limit,limit);
        v[0]=distance*std::cos(angle);v[2]=distance*std::sin(angle);
        v[1]-=io.MouseDelta.x*.005f;
    }
    if(pan) {
        float lens=v[3]*project.evaluate(cursor)[5];
        float scale=2*distance/(ui::GetItemRectSize().y*std::max(.01f,lens));
        float x=-io.MouseDelta.x*scale,y=io.MouseDelta.y*scale;
        float sn=std::sin(v[1]),cs=std::cos(v[1]);
        p.aim[0]+=x*cs-y*sn*v[2]/distance;
        p.aim[1]+=y*v[0]/distance;
        p.aim[2]+=x*sn+y*cs*v[2]/distance;
    }
    if(io.MouseWheel) {
        // Keep the pivot under the crosshair when dollying in for a close-up.
        float factor=std::exp(-io.MouseWheel*(io.KeyShift?.38f:.14f));
        factor=std::max(.1001f/v[0],std::min(factor,10000.f/distance));
        v[0]*=factor;v[2]*=factor;
    }
}
static float minimumValue() {return curvePort==5 || curvePort==6?.15f:0.f;}
static void setPoint(int ms,float value) {
    for(int i=0;i<project.keyCount;i++) if(project.keys[i].port==curvePort && project.keys[i].ms==ms) {
        selectedPoint=i;return;
    }
    if(project.keyCount==KeyLimit) {status="Curve key limit reached";return;}
    selectedPoint=project.keyCount++;
    project.keys[selectedPoint]={curvePort,ms,SmoothKey,std::clamp(value,minimumValue(),8.f)};
    dirty=true;
}
static void removePoint(int i) {
    for(int j=i+1;j<project.keyCount;j++) project.keys[j-1]=project.keys[j];
    project.keyCount--;selectedPoint=-1;dirty=true;
}
static void motionToolbar() {
    static unsigned doc=0;
    if(doc!=documentId) {doc=documentId;selectedPoint=-1;curvePort=4;curveView=true;}
    if(selectedPoint>=project.keyCount || (selectedPoint>=0 && project.keys[selectedPoint].port!=curvePort)) selectedPoint=-1;
    ui::SameLine();
    if(keyButton("Curves",curveView)) curveView=true;
    ui::SameLine();
    if(keyButton("Events",!curveView)) curveView=false;
    ui::SameLine();
    if(!curveView) {
        if(ui::Button("+ Event") && project.count<32) {
            clip=project.count++;
            project.clips[clip]={1,std::min(cursor,project.duration()-2),2};
            dirty=true;
        }
        return;
    }
    ui::SetNextItemWidth(124);
    if(ui::BeginCombo("##port",targets[curvePort])) {
        for(int p=0;p<project.ports();p++) {
            bool used=false;
            for(int i=0;i<project.keyCount;i++) used|=project.keys[i].port==p;
            std::string label=std::string(targets[p])+(used?"  *":"");
            if(ui::Selectable(label.c_str(),p==curvePort)) {curvePort=p;selectedPoint=-1;}
        }
        ui::EndCombo();
    }
    ui::SetItemTooltip("A keyed curve replaces the Params output. Delete its last point to restore Params.");
    ui::SameLine();
    if(ui::Button("+ Key")) {playing=false;setPoint(int(cursor*1000+.5f),project.evaluate(cursor)[curvePort]);}
    if(selectedPoint>=0) {
        auto& k=project.keys[selectedPoint];
        ui::SameLine();ui::SetNextItemWidth(82);
        dirty|=ui::DragFloat("##level",&k.value,.01f,minimumValue(),8.f,"%.3f",ImGuiSliderFlags_AlwaysClamp);
        ui::SameLine();ui::SetNextItemWidth(90);
        dirty|=ui::Combo("##shape",&k.ease,"Hold\0Linear\0Spline\0");
        ui::SameLine();if(ui::Button("Remove")) removePoint(selectedPoint);
    } else if(ui::GetWindowWidth()>1130) {
        ui::SameLine();ui::TextDisabled("Double-click to add   /   Right-click to remove");
    }
}
static void drawCurve(V a,float x,float scale,float t,bool click,bool active,bool hover) {
    auto* d=ui::GetWindowDrawList();
    auto mouse=ui::GetMousePos();
    static float ceiling=2;
    static int drag=-1;
    if(!active || click) {
        ceiling=2;
        for(int i=0;i<project.keyCount;i++) if(project.keys[i].port==curvePort)
            ceiling=std::max(ceiling,std::ceil(project.keys[i].value));
    }
    float top=a.y+51,bottom=a.y+111,end=x+project.duration()*scale;
    auto y=[&](float v){return bottom-(bottom-top)*v/ceiling;};
    int hit=-1;
    float best=64;
    for(int i=0;i<project.keyCount;i++) {
        auto k=project.keys[i];if(k.port!=curvePort) continue;
        float dx=mouse.x-x-k.ms*.001f*scale,dy=mouse.y-y(k.value);
        if(dx*dx+dy*dy<best) {hit=i;best=dx*dx+dy*dy;}
    }
    if(click) {
        selectedPoint=drag=hit;
        if(hit<0 && mouse.x>=x && ui::IsMouseDoubleClicked(0)) {
            setPoint(int(t*1000+.5f),(bottom-mouse.y)*ceiling/(bottom-top));drag=selectedPoint;
        }
        cursor=selectedPoint<0?t:project.keys[selectedPoint].ms*.001f;
    }
    if(active && drag<0) cursor=t;
    if(active && drag>=0 && drag<project.keyCount && ui::IsMouseDragging(0)) {
        auto& key=project.keys[drag];
        int ms=int(t*1000+.5f);
        bool free=true;
        for(int i=0;i<project.keyCount;i++) if(i!=drag && project.keys[i].port==curvePort && project.keys[i].ms==ms) free=false;
        if(free) key.ms=ms;
        key.value=std::clamp((bottom-mouse.y)*ceiling/(bottom-top),minimumValue(),ceiling);
        cursor=key.ms*.001f;dirty=true;
    }
    if(hover && hit>=0 && ui::IsMouseClicked(1)) removePoint(hit);
    d->AddRectFilled(V(x,a.y+46),V(end,a.y+118),ink);
    for(int i=0;i<=2;i++) {
        float v=ceiling*.5f*i;
        char label[16];snprintf(label,sizeof label,"%.1f",v);
        d->AddText(V(a.x,y(v)-6),dim,label);
        d->AddLine(V(x,y(v)),V(end,y(v)),graphite);
    }
    bool used=false;
    for(int i=0;i<project.keyCount;i++) used|=project.keys[i].port==curvePort;
    if(!used) d->AddText(V(x+10,top+6),dim,"Params active    /    + Key to animate this output");
    else {
        for(float px=x;px<=end;px+=2)
            d->PathLineTo(V(px,y(sampleTrack(project.keys,project.keyCount,curvePort,(px-x)*1000/scale,0))));
        d->PathStroke(amber,1.8f);
    }
    for(int i=0;i<project.keyCount;i++) {
        auto k=project.keys[i];if(k.port!=curvePort) continue;
        V pos(x+k.ms*.001f*scale,y(k.value));
        d->AddCircleFilled(pos,5,i==selectedPoint?paper:amber);
        d->AddCircleFilled(pos,2,ink);
        if(hover && i==hit) ui::SetTooltip("%.3f s   %.3f",k.ms*.001f,k.value);
    }
}
