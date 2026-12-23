#pragma once
// Navigation is an editor-only pose. It never enters the document until captured.
struct Flight {
    bool detached=false,looking=false;
    unsigned document=0;
    GpuOp pose{};
    POINT start{},center{};
    float speed=3;
    bool raw=false;
    LONG rawX=0,rawY=0;
    void readMouse(LPARAM data) {
        RAWINPUT input{};
        UINT bytes=sizeof input;
        if(GetRawInputData((HRAWINPUT)data,RID_INPUT,&input,&bytes,sizeof(RAWINPUTHEADER))!=sizeof input ||
           input.header.dwType!=RIM_TYPEMOUSE) return;
        auto& mouse=input.data.mouse;
        if(mouse.usFlags&MOUSE_MOVE_ABSOLUTE) {raw=false;return;}
        rawX+=mouse.lLastX;rawY+=mouse.lLastY;
    }

    void begin(float t,const GpuOp* ops) {
        if(detached) return;
        if(cameraAt(ops,t*1000,&pose)<0)
            pose={Camera,0,{6,0,0,2},{},SmoothKey};
        document=documentId;
        detached=true;
    }
    void move(float dx,float dy,float forward,float side,float up,float distance) {
        float* v=pose.arg;
        float* target=pose.aim;
        float yaw=v[1],radius=v[0],height=v[2];
        float length=std::hypot(radius,height);
        float x=target[0]+radius*std::sin(yaw),y=target[1]+height,z=target[2]-radius*std::cos(yaw);
        // Keep the eye fixed while looking around. Preserve the focus distance
        // and the unwrapped azimuth so a key can continue an existing orbit.
        if(dx || dy) {
            yaw-=dx*.003f;
            float limit=std::acos(std::min(1.f,.1001f/length));
            float pitch=std::clamp(std::atan2(height,radius)+dy*.003f,-limit,limit);
            v[0]=radius=length*std::cos(pitch);
            v[1]=yaw;
            v[2]=height=length*std::sin(pitch);
        }
        float sn=std::sin(yaw),cs=std::cos(yaw);
        float step=distance/std::max(1.f,std::sqrt(forward*forward+side*side+up*up));
        target[0]=x-radius*sn+step*(side*cs-forward*sn*radius/length);
        target[1]=y-height+step*(up-forward*height/length);
        target[2]=z+radius*cs+step*(side*sn+forward*cs*radius/length);
    }
    const GpuOp* view() const {
        if(!detached) return live;
        static GpuOp scratch[GSize];
        std::copy_n(live,GGrid,scratch);
        scratch[GGrid]=pose;scratch[GGrid].count=0;
        return scratch;
    }
    void release() {
        if(looking && GetForegroundWindow()==owner) SetCursorPos(start.x,start.y);
        looking=false;
    }
    void reset() {release();detached=false;document=documentId;}
} flight;

static void flyViewport() {
    auto& io=ui::GetIO();
    if(!flight.looking && ui::IsItemClicked(1) && !io.KeyAlt && !io.KeyCtrl && !io.WantTextInput) {
        flight.begin(cursor,live);
        playing=false;
        GetCursorPos(&flight.start);
        V a=ui::GetItemRectMin(),b=ui::GetItemRectMax();
        V middle((a.x+b.x)*.5f,(a.y+b.y)*.5f);
        flight.center={LONG(middle.x),LONG(middle.y)};
        ClientToScreen(owner,&flight.center);
        SetCursorPos(flight.center.x,flight.center.y);
        flight.rawX=flight.rawY=0;
        flight.looking=true;
    }
    if(!flight.looking) return;
    if(!ui::IsMouseDown(1) || !ui::IsItemActive() || GetForegroundWindow()!=owner || io.WantTextInput) {
        flight.release();return;
    }
    ui::SetMouseCursor(ImGuiMouseCursor_None);
    ui::SetItemKeyOwner(ImGuiKey_MouseWheelY);
    POINT p;
    if(!GetCursorPos(&p)) return;
    if(p.x!=flight.center.x || p.y!=flight.center.y) SetCursorPos(flight.center.x,flight.center.y);
    flight.speed=std::clamp(flight.speed*std::exp(.25f*io.MouseWheel),.01f,500.f);
    auto axis=[](ImGuiKey a,ImGuiKey b){return float(ui::IsKeyDown(a))-float(ui::IsKeyDown(b));};
    float step=flight.speed*std::min(io.DeltaTime,.1f)*(io.KeyShift?4.f:1.f);
    float dx=float(flight.raw?flight.rawX:p.x-flight.center.x);
    float dy=float(flight.raw?flight.rawY:p.y-flight.center.y);
    flight.rawX=flight.rawY=0;
    flight.move(dx,dy,
                axis(ImGuiKey_W,ImGuiKey_S),axis(ImGuiKey_D,ImGuiKey_A),axis(ImGuiKey_E,ImGuiKey_Q),step);
}
