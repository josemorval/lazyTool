#pragma once
// Drive the actual canvas, including hit testing, focus, shortcuts and mouse release.
static int testGrid() {
    auto& io=ui::GetIO();
    io.DisplaySize=V(1440,900);
    io.IniFilename=nullptr;
    io.ConfigInputTrickleEventQueue=false;
    unsigned char* pixels;
    int width,height;
    io.Fonts->GetTexDataAsRGBA32(&pixels,&width,&height);
    project=newGraph();selectScene();
    auto frame=[&](int x,int y,bool down=false,bool shift=false,bool ctrl=false,ImGuiKey key=ImGuiKey_None) {
        io.AddMousePosEvent(72.f+124*x,62.f+44*y);
        io.AddMouseButtonEvent(0,down);
        io.AddKeyEvent(ImGuiMod_Shift,shift);
        io.AddKeyEvent(ImGuiMod_Ctrl,ctrl);
        if(key!=ImGuiKey_None) io.AddKeyEvent(key,true);
        ui::NewFrame();
        ui::SetNextWindowPos(V(0,0));ui::SetNextWindowSize(V(1100,800));
        ui::Begin("Operators",nullptr,ImGuiWindowFlags_NoTitleBar);
        gpuGrid();
        ui::End();ui::Render();
        if(key!=ImGuiKey_None) io.AddKeyEvent(key,false);
    };
    auto click=[&](int x,int y,bool shift=false) {
        frame(x,y,true,shift);frame(x,y,false,shift);
    };
    auto drag=[&](int x,int y,int u,int v,bool ctrl=false) {
        frame(x,y,true,false,ctrl);frame(u,v,true,false,ctrl);frame(u,v,false,false,ctrl);
    };
    auto group=[](int x,int y) {
        int i=x+y*GCols;
        return marked.count()==3 && project.gpu[i].kind==Surface &&
            project.gpu[i+GCols].kind==Generate && project.gpu[i+2*GCols].kind==Material;
    };
    frame(0,0);click(0,0);click(0,2,true);
    if(!group(0,0)) return 61;
    drag(0,1,1,1);
    if(!group(1,0) || project.gpu[GCols].kind || project.gpu[3*GCols].kind!=Draw) return 62;
    drag(1,0,1,1);
    if(!group(1,1) || project.gpu[1].kind) return 63;
    drag(1,3,1,2);
    if(!group(1,0) || project.gpu[1+3*GCols].kind) return 64;
    drag(1,0,2,0);
    if(!group(1,0) || project.gpu[2].kind!=Backdrop) return 65;
    frame(1,0,false,false,true,ImGuiKey_C);
    click(3,0);frame(3,0,false,false,true,ImGuiKey_V);
    if(!group(3,0) || project.gpu[1].kind!=Surface) return 66;
    frame(3,0,false,false,true,ImGuiKey_X);
    if(project.gpu[3].kind || project.gpu[3+GCols].kind) return 67;
    click(4,2);frame(4,2,false,false,true,ImGuiKey_V);
    if(!group(4,2)) return 68;
    drag(4,3,5,3,true);
    if(!group(5,2) || project.gpu[4+2*GCols].kind!=Surface) return 69;
    stepHistory(-1);
    if(project.gpu[5+2*GCols].kind || project.gpu[4+2*GCols].kind!=Surface) return 70;
    if(!load("projects/FluxEvents.project")) return 71;
    int call=GCols+1;
    EventMap layout;
    if(!mapCalls(project,layout) || layout.call[call+GCols]!=call) return 72;
    pick(0);
    if(transfer(snapshot(),1,2,false)) return 73;
    pick(call+GCols);
    if(!transfer(snapshot(),3,0,true) || project.gpu[call].kind ||
       project.gpu[call+3].kind!=EventCall) return 74;
    gpuPage=false;
    project.grid[1]={};project.grid[columns+1]={};
    project.grid[0]={Value};project.grid[columns]={Gain};
    pick(0);extendSelection(columns,true,false);
    if(!transfer(snapshot(),1,0,true) || project.grid[0].kind ||
       project.grid[1].kind!=Value || project.grid[columns+1].kind!=Gain) return 75;
    // Drag k.w through alternating ready/pending buffer reads. A collapsing
    // preview used to move the active field by the full height of the plot.
    project=newGraph();selectScene();selectCell(GCols);
    live[GCols]=project.gpu[GCols];
    Monitor data={};data.count=256;nodeMonitor=&data;
    auto inspectorFrame=[&](V mouse,bool down,int readyRows) {
        data.rows=readyRows;needsApply=false;
        io.AddMousePosEvent(mouse.x,mouse.y);io.AddMouseButtonEvent(0,down);
        ui::NewFrame();
        ui::SetNextWindowPos(V(0,0));ui::SetNextWindowSize(V(360,780));
        ui::Begin("Inspector",nullptr,ImGuiWindowFlags_NoTitleBar);
        ui::PushItemWidth(-1);
        gpuInspector();
        V center=ui::GetItemRectMin(),end=ui::GetItemRectMax();
        center=V((center.x+end.x)*.5f,(center.y+end.y)*.5f);
        ui::PopItemWidth();ui::End();
        recordEdit(ui::GetActiveID());
        ui::Render();
        return center;
    };
    float before=project.gpu[GCols].arg[3];
    io.AddKeyEvent(ImGuiMod_Ctrl,false);
    inspectorFrame(V(0,0),false,256);
    V field=inspectorFrame(V(0,0),false,256);
    inspectorFrame(field,true,256);
    for(int j=1;j<=8;j++) {
        V pos=inspectorFrame(V(field.x+j*4,field.y),true,j%2?0:256);
        if(pos.x!=field.x || pos.y!=field.y || !ui::GetActiveID()) return 76;
    }
    inspectorFrame(V(field.x+32,field.y),false,256);
    nodeMonitor=nullptr;
    if(project.gpu[GCols].arg[3]==before) return 77;
    if(revision!=1) return 79;
    stepHistory(-1);
    if(project.gpu[GCols].arg[3]!=before) return 78;

    // Change an empty slot via the Inspector > Geometry > Surface submenu.
    selectCell(4);
    auto menuFrame=[&](V point,bool pressed=false) {inspectorFrame(point,pressed,0);};
    auto& popups=ui::GetCurrentContext()->OpenPopupStack;
    V combo(60,35);
    menuFrame(combo);menuFrame(combo,true);menuFrame(combo);menuFrame(combo);
    if(popups.Size!=1 || !popups[0].Window) return 80;
    auto firstItem=[](ImGuiWindow* window) {return V(window->Pos.x+24,window->Pos.y+14);};
    V geometry=firstItem(popups[0].Window);
    for(int j=0;j<20;j++) menuFrame(geometry);
    if(popups.Size!=2 || !popups[1].Window) return 81;
    V surfaceItem=firstItem(popups[1].Window);
    menuFrame(surfaceItem);menuFrame(surfaceItem,true);menuFrame(surfaceItem);
    if(project.gpu[4].kind!=Surface || popups.Size) return 82;
    return 0;
}
