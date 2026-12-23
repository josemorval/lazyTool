#pragma once
static void editGpu() { dirty=true; needsApply=true; }
#include "blocks.h"
#include "node_view.h"
#include "operator_menu.h"
#include "pass_ui.h"
static void newScene(bool blank=false) {
    if(!confirmChange()) return;
    if(blank) project=Project{};
    else if(!project.read("src/examples/Showcase.project")) {
        status="Cannot read src/examples/Showcase.project";return;
    }
    path.clear();selected=0;selectScene();dirty=false;
    status=blank?"Completely New":"New";cursor=blank?1.f:2.24f;playing=false;
}
static void gpuGrid() {
    blockKeys();
    layoutMap=EventMap{};mapCalls(project,layoutMap);
    static float zoom=1.f;
    int used=0;
    for(int i=0;i<GGrid;i++) if(project.gpu[i].kind) ++used;
    ui::TextColored(rgb(gpuError.empty()?amber:red),"GPU %d/%d",used,GGrid);
    ui::SameLine();
    if(ui::SmallButton("-")) zoom-=.15f;
    ui::SameLine();
    if(ui::SmallButton("+")) zoom+=.15f;
    ui::SameLine();
    if(ui::SmallButton("1:1")) zoom=1;
    ui::SameLine();
    bool fit=ui::SmallButton("Fit");
    ui::SameLine();
    if(ui::SmallButton("Find FX")) {
        for(int n=1;n<=GGrid;n++) {
            int slot=(gpuSelection+n)%GGrid;
            if(project.gpu[slot].kind==FxScene) {selectCell(slot);break;}
        }
    }
    ui::SetItemTooltip("Jump to the next Scene Color on this canvas.");
    if(marked.count()>1) {ui::SameLine();ui::TextColored(rgb(amber),"%d selected",int(marked.count()));}
    float free=ui::GetContentRegionAvail().y;
    ui::PushStyleColor(ImGuiCol_ChildBg,ink);
    ui::BeginChild("Canvas",V(0,std::max(120.f,free-(gpuError.empty()?26:88))),0,ImGuiWindowFlags_HorizontalScrollbar);
    if(ui::IsWindowHovered()) {
        auto& io=ui::GetIO();
        if(io.KeyCtrl) zoom+=io.MouseWheel*.10f;
        if(ui::IsMouseDragging(2)) {
            ui::SetScrollX(ui::GetScrollX()-io.MouseDelta.x);
            ui::SetScrollY(ui::GetScrollY()-io.MouseDelta.y);
        }
    }
    float base=std::clamp(std::floor((ui::GetWindowWidth()-28)/3),90.f,124.f);
    constexpr float rowHeight=44.f;
    if(fit) {
        int cols=1,usedRows=1;
        for(int i=0;i<GGrid;i++) if(project.gpu[i].kind || layoutMap.call[i]>=0) {
            cols=std::max(cols,i%GCols+1);usedRows=std::max(usedRows,i/GCols+1);
        }
        zoom=std::min({1.f,(ui::GetWindowWidth()-32)/(cols*base),(ui::GetWindowHeight()-32)/(usedRows*rowHeight)});
        ui::SetScrollX(0);ui::SetScrollY(0);
    }
    zoom=std::clamp(zoom,.12f,1.65f);
    float w=std::max(12.f,std::floor(base*zoom)),h=std::max(6.f,std::floor(rowHeight*zoom));
    static int previousSelection=-1;
    if(previousSelection!=gpuSelection && gpuSelection<GGrid && !ui::IsMouseDown(0) && !fit) {
        float left=8+(gpuSelection%GCols)*w,top=10+(gpuSelection/GCols)*h;
        float width=ui::GetWindowWidth()-15,height=ui::GetWindowHeight()-15;
        if(left<ui::GetScrollX() || left+w>ui::GetScrollX()+width)
            ui::SetScrollX(std::max(0.f,left+w*.5f-width*.5f));
        if(top<ui::GetScrollY() || top+h>ui::GetScrollY()+height)
            ui::SetScrollY(std::max(0.f,top+h*.5f-height*.5f));
    }
    previousSelection=gpuSelection;
    V origin=ui::GetCursorScreenPos();
    origin.x+=8;origin.y+=10;
    ui::SetCursorScreenPos(origin);
    bool compactView=w<76 || h<40;
    auto* d=ui::GetWindowDrawList();
    V lo=d->GetClipRectMin(),hi=d->GetClipRectMax();
    float step=std::max(10.f,18*zoom);
    for(float y=origin.y;y<hi.y;y+=step) if(y>=lo.y)
        for(float x=origin.x;x<hi.x;x+=step) if(x>=lo.x)
            d->AddCircleFilled(V(x,y),1,IM_COL32(76,54,39,255),4);

    for(int i=0;i<GGrid;i++) if(project.gpu[i].kind==LayoutFrame && !project.muted[i]) {
        const float* k=project.gpu[i].arg;
        V a(origin.x+(i%GCols)*w,origin.y+(i/GCols)*h);
        V b(a.x+roundf(k[0])*w,a.y+roundf(k[1])*h);
        d->AddRectFilled(a,b,ui::ColorConvertFloat4ToU32(ImVec4(k[2],k[3],.5f,.14f)));
        d->AddRect(a,b,ui::ColorConvertFloat4ToU32(ImVec4(k[2],k[3],.5f,.85f)),2);
    }
    constexpr ImU32 mesh=IM_COL32(255,199,89,255),compute=IM_COL32(255,137,46,255),
        draw=IM_COL32(255,84,48,255),shader=IM_COL32(255,128,112,255),
        image=IM_COL32(225,155,105,255),buffer=IM_COL32(122,198,181,255),
        sim=IM_COL32(241,201,125,255),eventColor=IM_COL32(186,151,255,255);
    constexpr ImU32 colors[]={0,mesh,compute,compute,shader,draw,image,image,shader,lemon,buffer,sim,shader,draw,
        buffer,buffer,compute,sim,sim,image,image,draw,eventColor,eventColor,image,mesh,buffer,lemon,buffer,buffer,buffer,buffer,buffer,buffer,buffer,buffer,buffer,buffer,eventColor,mesh};
    static_assert(IM_ARRAYSIZE(colors)==GEnd);
    const char* labels[]={"","VS","CS","CS","PS","DRAW","PS","TEX","POST","CUT","SRV","90 Hz","HLSL","STRIP",
        "SAVE","READ","CS","SIM","SIM","TEX","HDR","GPU","DEF","RUN","3D","SUN","GI","FOG","FX", "FX", "FX", "FX", "FX", "FX", "FX", "FX", "IN","OUT","BOX","SPOT"};
    for(int i=0;i<GGrid;i++) {
        ui::PushID(1000+i);
        const auto& op=project.gpu[i];
        V a(origin.x+(i%GCols)*w,origin.y+(i/GCols)*h);
        V b(a.x+w,a.y+h);
        ui::SetCursorScreenPos(a);
        ui::InvisibleButton("cell",V(w,h));
        bool ghost=!op.kind && layoutMap.call[i]>=0;
        gridPress(i,ghost);
        bool hover=ui::IsItemHovered();
        const auto& title=project.stage[ghost?layoutMap.origin[i]:i];
        if(hover && !ghost) ui::SetTooltip("%s  %s  %s%s%s",cellName(i).c_str(),gpuNames[op.kind],
            project.resource[i].data(),title.empty()?"":"\n",title.c_str());
        if(hover && ui::IsMouseDoubleClicked(0) && (*defaults[op.kind] || !passRoles(op.kind).empty())) shaderOpen=true;
        bool active=marked[i] && clip<0;
        ImU32 color=project.muted[i]?IM_COL32(111,118,123,255):colors[op.kind];
        int kind=ghost?project.gpu[layoutMap.origin[i]].kind:op.kind;
        if(ghost) {
            color=eventColor;
            active|=marked[layoutMap.call[i]] && clip<0;
            if(hover) ui::SetTooltip("Call %s / %s from %s",cellName(layoutMap.call[i]).c_str(),
                                      gpuNames[kind],cellName(layoutMap.origin[i]).c_str());
        }
        if(!kind && (hover || active)) {
            d->AddRectFilled(a,b,IM_COL32(232,135,60,active?19:10));
            d->AddRect(a,b,IM_COL32(235,158,92,active?92:46));
            if(w>=42 && h>=20) d->AddText(V(a.x+6,a.y+3),dim,cellName(i).c_str());
        } else if(kind) {
            float stroke=std::clamp(std::floor(h*.075f),1.f,4.f);
            ImU32 frame=color;
            if(ghost) frame=IM_COL32(125,96,164,255);
            d->AddRectFilled(a,b,frame);
            V inner(a.x+stroke,a.y+stroke),end(b.x-stroke,b.y-stroke);
            d->AddRectFilled(inner,end,active?IM_COL32(90,47,19,255):hover?IM_COL32(70,49,35,255):
                             ghost?IM_COL32(33,25,42,255):graphite);
            if(active || hover) d->AddRect(inner,end,active?paper:amber,0,0,active?2.f:1.f);
            d->PushClipRect(inner,end,true);
            auto text=[&](float x,float y,float maxWidth,ImU32 tint,const char* str) {
                float fs=ui::GetFontSize()*std::clamp(maxWidth/std::max(1.f,ui::CalcTextSize(str).x),.75f,1.f);
                d->AddText(ui::GetFont(),fs,V(a.x+x,a.y+y),tint,str);
            };
            if(compactView) {
                if(h>=18 && w>=30) {
                    if(w>=68) text(5,h*.5f-7,w-10,color,title.empty()?gpuNames[kind]:title.c_str());
                    else text(5,h*.5f-7,w-10,color,cellName(i).c_str());
                }
            } else {
                float pad=stroke+5;
                text(pad,h*.5f-16,w-2*pad,ghost || project.muted[i]?dim:paper,title.empty()?gpuNames[kind]:title.c_str());
                text(pad,h*.5f,w-2*pad,color,cellName(i).c_str());
                char info[64];
                snprintf(info,sizeof info,"%s",labels[kind]);
                if(kind==Generate || kind==Particles || kind==Dispatch || kind==Feedback)
                    snprintf(info,sizeof info,"x%d",op.count);
                if(kind==Volume) snprintf(info,sizeof info,"%d steps",op.count);
                if(kind==Pbd) snprintf(info,sizeof info,"%d @90Hz",simulationCount(project.source[ghost?layoutMap.origin[i]:i]));
                if(kind==Surface || kind==Texture) snprintf(info,sizeof info,"%dx%d",op.count?op.count:512,op.count?op.count:512);
                if(project.resource[i][0]) snprintf(info,sizeof info,"%s",project.resource[i].data());
                if(kind==LoadBuffer) snprintf(info,sizeof info,"From %c",'A'+std::clamp(op.count,0,int(GCols)-1));
                if(ghost) snprintf(info,sizeof info,"via %s",cellName(layoutMap.call[i]).c_str());
                if(!title.empty()) snprintf(info,sizeof info,"%s",gpuNames[kind]);
                if(kind==EventCall && op.count>1) snprintf(info,sizeof info,"Call x%d",op.count);
                float detailX=pad+ui::CalcTextSize(cellName(i).c_str()).x+7;
                text(detailX,h*.5f,w-pad-detailX,dim,project.muted[i]?"OFF":info);
            }
            d->PopClipRect();
        }
        if(ui::BeginPopupContextItem("operations")) {
            if(ghost) {
                if(ui::MenuItem("Go to call")) selectCell(layoutMap.call[i]);
                if(ui::MenuItem("Edit source")) selectCell(layoutMap.origin[i]);
            } else {
                ui::TextColored(rgb(amber),op.kind?"REPLACE OPERATOR":"ADD OPERATOR");
                int choice=operatorMenu(op.kind);
                if(choice>=0 && choice!=op.kind) {
                    selectCell(i);createOp(project,i,choice);editGpu();
                }
            }
            ui::Separator();blockMenu();
            ui::EndPopup();
        }
        ui::PopID();
    }
    finishGridInput(origin,w,h,w,h);
    ui::EndChild();
    ui::PopStyleColor();
    ui::TextDisabled("RMB Add   MMB Pan   Ctrl+Wheel Zoom");
    if(!gpuError.empty()) {
        ui::TextColored(ImVec4(1,.54f,.36f,1),gpuReady?"Last valid graph in use":"Graph not ready");
        ui::TextWrapped("%s",gpuError.c_str());
    }
}
static void gpuInspector() {
    int i=gpuSelection;
    auto& op=project.gpu[i];
    int kind=op.kind;
    ui::TextColored(rgb(amber),"[%s] %s",cellName(i).c_str(),gpuNames[kind]);
    if(i<GGrid && (kind || layoutMap.call[i]<0) && ui::BeginCombo("##operation",gpuNames[kind],ImGuiComboFlags_HeightLarge)) {
        int choice=operatorMenu(kind);
        if(kind) {
            ui::Separator();
            if(ui::MenuItem("Empty")) choice=GEmpty;
        }
        if(choice>=0 && choice!=kind) {
            kind=choice;createOp(project,i,kind);editGpu();
        }
        ui::EndCombo();
    }
    if(kind==GEmpty) {
        if(i<GGrid && layoutMap.call[i]>=0) {
            ui::TextWrapped("From %s in call %s",cellName(layoutMap.origin[i]).c_str(),cellName(layoutMap.call[i]).c_str());
            if(ui::Button("Edit source")) {selectCell(layoutMap.origin[i]);return;}
            if(gpuReady && gpuError.empty() && !needsApply) nodeView(i,live[i].kind);
        }
        return;
    }
    char title[64];
    strcpy_s(title,project.stage[i].c_str());
    ui::TextUnformatted(kind==Camera?"Shot name":"Stage name");
    if(ui::InputTextWithHint("##stage",gpuNames[kind],title,sizeof title)) {
        project.stage[i]=title;dirty=true;
    }
    ui::SetItemTooltip("Display label only. Resource names and HLSL references stay unchanged.");
    if(ui::Checkbox(kind==Filter && op.count<0?"Use built-in shader":"Bypass",&project.muted[i])) editGpu();
    if(kind==Filter && op.count<0) {
        int role=0;
        if(passOwner(i,role)) {
            ui::TextWrapped("%s",roles[role].tip);
            if(ui::Button("Edit pass HLSL")) shaderOpen=true;
            if(project.muted[i]) ui::TextDisabled("Using the built-in shader.");
            nodeView(i,kind);
        }
        return;
    }
    if(kind>=FxFocus && kind<=LayoutFrame) {
        opticalButtons(i,kind);
        if(kind!=LayoutFrame) nodeView(i,kind);
        if(kind<FxScene) postInspector(op);
        else if(kind==LayoutFrame) {
            if(ui::SliderFloat2("Cells",op.arg,1,16,"%.0f") || ui::SliderFloat2("Red / green",op.arg+2,0,1)) editGpu();
        } else ui::TextWrapped("%s",notes[kind].needs);
        return;
    }
    if(kind==EventDef) {
        if(opticalEvent(op.count)) {
            ui::TextWrapped("Shared %s shaders. Calls keep their own controls.",gpuNames[op.count]);
            if(ui::Button(project.source[i].empty()?"Collapse passes":"Expand passes")) togglePassStack(i);
            int row=i;
            if(project.source[i].empty()) for(int role:passRoles(op.count)) {
                row+=GCols;
                if(row<GGrid && ui::Button(roles[role].name)) {selectCell(row);shaderOpen=true;}
            }
        }
        auto old=project.resource[i];
        ui::TextUnformatted("Event name");
        if(ui::InputText("##eventName",project.resource[i].data(),32)) {
            bool unique=true;
            for(int j=0;j<GGrid;j++) if(j!=i && project.gpu[j].kind==EventDef &&
                !strcmp(old.data(),project.resource[j].data())) unique=false;
            if(unique) for(int j=0;j<GGrid;j++) if(project.gpu[j].kind==EventCall &&
                !strcmp(old.data(),project.resource[j].data())) project.resource[j]=project.resource[i];
            editGpu();
        }
        ui::TextWrapped("Stack nodes below Event. An empty cell or another Event ends the stack.");
        for(int j=0;j<GGrid;j++) if(project.gpu[j].kind==EventCall &&
            !strcmp(project.resource[i].data(),project.resource[j].data())) {
            if(ui::Button(("Go to call "+cellName(j)).c_str())) selectCell(j);
        }
        return;
    }
    if(kind==EventCall) {
        int def=definitionFor(project,i);
        if(ui::BeginCombo("##eventTarget",def<0?"Select event":project.resource[i].data())) {
            for(int j=0;j<GGrid;j++) if(project.gpu[j].kind==EventDef) {
                std::string name=cellName(j)+"  "+project.resource[j].data();
                if(ui::Selectable(name.c_str(),j==def)) {if(opticalEvent(project.gpu[j].count)) {
                        int target=project.gpu[j].count;
                        if(target==BounceGI) op={EventCall,0,{1.25f,2,1,2}};
                        else {project.setupPost(i,target);op.kind=EventCall;}
                    } else if(def>=0 && opticalEvent(project.gpu[def].count)) op={EventCall};
                    project.resource[i]=project.resource[j];editGpu();def=j;}
            }
            ui::EndCombo();
        }
        if(def<0) {ui::TextWrapped("Add an Event node first.");return;}
        int effect=project.gpu[def].count;
        if(opticalEvent(effect)) {
            if(ui::Button("Open passes")) {if(!project.source[def].empty()) togglePassStack(def);selectCell(def);return;}
            ui::SameLine();
            if(ui::Button("Make unique")) {
                expandOptics(i,def);
                return;
            }
            nodeView(i,kind);
            if(effect==BounceGI) {
                const char* labels[]={"Intensity","Reach","Color bleed","Highlight limit"};
                const float lo[]={0,.05f,0,.1f},hi[]={5,12,2,8};
                for(int n=0;n<4;n++) if(ui::SliderFloat(labels[n],op.arg+n,lo[n],hi[n])) editGpu();
            } else {
                GpuOp params=op;params.kind=effect;postInspector(params);
                params.kind=EventCall;op=params;
            }
            return;
        }
        int iterations=std::max(1,op.count);
        if(ui::DragInt("Iterations",&iterations,.2f,1,MaxEventIterations,"%d",ImGuiSliderFlags_AlwaysClamp)) {
            op.count=iterations;editGpu();
        }
        bool commit=op.aim[0]!=0;
        if(ui::Checkbox("Write back to Feedback",&commit)) {op.aim[0]=commit?1.f:0.f;editGpu();}
        ui::TextWrapped("Repeat a Transform stack. Each pass reads the previous result. Write back requires Feedback immediately above Call.");
        if(ui::Button("Go to definition")) {selectCell(def);return;}
        if(gpuError.empty() && eventMap.call[i]==i) {
            int last=eventMap.last[i];
            ui::TextDisabled("%d steps / %s",1+(last-i)/GCols,gpuNames[live[last].kind]);
            nodeView(last,live[last].kind);
        }
        return;
    }
    int parent=eventParent(project,i);
    if(parent>=0) {
        ui::TextWrapped("Event  %s",project.resource[parent].data());
        if(!needsApply && gpuError.empty()) for(int j=0;j<GGrid;j++) if(eventMap.origin[j]==i && eventMap.call[j]>=0) {
            if(ui::Button(("Inspect "+cellName(j)).c_str())) selectCell(j);
        }
    } else if(kind!=Directional && kind!=Spotlight && kind!=BounceGI) nodeView(i,kind);
    const auto flags=ImGuiSliderFlags_AlwaysClamp;
    if(kind==Draw) {
        if(ui::InputText("Screen target",project.resource[i].data(),32)) editGpu();
        ui::TextWrapped("Leave blank for the scene. Named targets accumulate signed RGBA in screen space without depth. Item positions use UV and size uses screen height.");
        if(project.resource[i][0]) ui::Text("Sample tex_%s",project.resource[i].data());
    }
    if(kind==Store || kind==Recall || kind==Canvas || kind==Snapshot) {
        ui::TextUnformatted("Resource name");
        if(ui::InputText("##resource",project.resource[i].data(),32)) editGpu();
        ui::TextWrapped("HLSL  %s_%s",kind==Store || kind==Recall?"buf":"tex",project.resource[i].data());
        if(kind==Canvas) {
            ui::TextUnformatted("Resolution");
            if(ui::DragInt("##pixels",&op.count,1,1,TexLimit,"%d",flags)) editGpu();
        } else {
            if(kind==Store) ui::TextWrapped("Copy the current Item stream for later passes.");
            if(kind==Recall) ui::TextWrapped("Read a Store from this or an earlier column.");
            if(kind==Snapshot) ui::TextWrapped("Capture HDR at this point in the filter chain.");
            return;
        }
    }
    if(kind==Texture) {
        int pixels=op.count?op.count:512;
        ui::TextUnformatted("Resolution");
        if(ui::DragInt("##pixels",&pixels,1,1,TexLimit,"%d",flags)) {op.count=pixels;editGpu();}
    }
    if(kind==Texture || kind==Canvas) {
        float side=float(op.count?op.count:512);
        ui::TextDisabled("%.1f MiB HDR",side*side/131072.f);
    }
    if(kind==Volume) {
        ui::TextUnformatted("Ray samples");
        if(ui::DragInt("##samples",&op.count,1,1,512,"%d",flags)) editGpu();
    }
    if(kind==Directional || kind==Spotlight || kind==BounceGI) {
        auto slider=[&](const char* label,float& v,float lo,float hi) {
            ui::TextUnformatted(label);ui::PushID(label);
            if(ui::SliderFloat("##v",&v,lo,hi,"%.2f",flags)) editGpu();
            ui::PopID();
        };
        auto& a=op.arg;
        if(kind==Spotlight) {
            ui::TextUnformatted("Position");
            if(ui::DragFloat3("##position",a,.025f)) editGpu();
            ui::TextUnformatted("Target");
            if(ui::DragFloat3("##target",op.aim,.025f)) editGpu();
            ui::TextUnformatted("Cone angle");
            if(ui::SliderInt("##cone",&op.count,5,150,"%d degrees",flags)) editGpu();
            ui::TextUnformatted("Intensity");
            if(ui::DragFloat("##power",a+3,.5f,0,5000,"%.1f",flags)) editGpu();
            slider("Shadow strength",op.aim[3],0,1);
        } else if(kind==Directional) {
            slider("Azimuth (deg)",a[0],-180,180);
            slider("Elevation (deg)",a[1],-89,89);
            slider("Intensity",a[2],0,10);
            ui::TextUnformatted("Light color");
            if(ui::ColorEdit3("##light",op.aim,ImGuiColorEditFlags_Float)) editGpu();
            slider("Shadow strength",a[3],0,1);
            slider("Shadow softness",op.aim[3],0,3);
            ui::TextUnformatted("Shadow width");
            if(ui::SliderInt("##span",&op.count,1,200,"%d units",flags)) editGpu();
            ui::TextWrapped("Affects opaque Draw and Indirect surfaces. Shadow map centered at world origin.");
        } else {
            opticalButtons(i,kind);
            slider("Bounce intensity",a[0],0,5);
            slider("Reach (units)",a[1],.05f,12);
            slider("Color bleed",a[2],0,2);
            slider("Highlight limit",a[3],.1f,8);
            ui::TextWrapped("Samples visible HDR geometry. Runs before DOF and bloom.");
        }
        if(parent<0) nodeView(i,kind);
        return;
    }
    if(kind==Indirect) {ui::TextWrapped("Compact positive sizes on GPU, then draw indexed instances.");return;}
    if(kind==LoadBuffer) {
        ui::TextUnformatted("Source column");
        if(ui::Combo("##from",&op.count,"A\0B\0C\0D\0E\0F\0G\0H\0")) editGpu();
        ui::TextWrapped("Reads the final instance buffer of a column to the left.");
    }
    const char* bodyReader=nullptr;
    if(kind==Generate) for(int j=0;j<GGrid;j++)
        if(project.gpu[j].kind==Pbd && !project.muted[j] &&
           project.source[j].find("// @grid")==std::string::npos) {
            if(project.source[j].find("Body sampleBody(")!=std::string::npos) bodyReader="sampleBody";
            if(project.source[j].find("Body atBall(")!=std::string::npos) bodyReader="atBall";
        }
    if(bodyReader && solverSize(live)>0 && ui::Button("Use simulated bodies")) {
        op.count=solverSize(live);
        op.arg[0]=1;
        project.source[i]=std::string("Body body = ")+bodyReader+"(id);\nitem.pos = body.pr.xyz;\nitem.size = body.pr.w * k.x;";
        editGpu();
    }
    if(kind==Particles && project.source[i].starts_with("// @analytic"))
        ui::TextWrapped("Analytic emitter. Recomputed at the timeline time, without feedback.");
    if(kind==Surface && project.source[i].starts_with("// @billboard"))
        ui::TextWrapped("Billboard. Local XY faces the camera. item.angle rotates the sprite.");
    if(kind==Surface || kind==Generate || kind==Dispatch || kind==Feedback || kind==Particles) {
        ui::TextUnformatted(kind==Surface?"Mesh resolution":"Instance count");
        if(ui::DragInt("##count",&op.count,1,kind==Surface?3:1,kind==Surface?MeshLimit:GMax,"%d",flags)) editGpu();
    }
    if(kind==Ribbon) {
        ui::TextUnformatted("Segments");
        if(ui::DragInt("##segments",&op.count,1,4,SegmentLimit,"%d",flags)) editGpu();
    }
    if(kind==Camera) {
        float t=op.count*.001f;
        ui::TextUnformatted("Camera key");
        if(ui::SliderFloat("##cut",&t,0,project.duration()-.001f,"%.3f s",flags)) {
            int ms=int(t*1000+.5f);
            if(cameraTimeFree(i,ms)) {op.count=ms;cursor=ms*.001f;playing=false;editGpu();}
        }
        ui::TextUnformatted("To next key");
        if(ui::Combo("##ease",&op.ease,"Hold (cut)\0Linear\0Spline\0")) editGpu();
        if(ui::Button("Go to key")) {cursor=op.count*.001f;playing=false;}
        ui::SameLine();
        if(ui::Button("Delete key")) {createOp(project,i,GEmpty);selectCell(0);editGpu();return;}
        ui::TextDisabled("Alt + drag to orbit");
        ui::TextDisabled("Alt + right drag to pan");
        ui::TextDisabled("Alt + wheel to zoom");
    }
    if(kind==Draw || kind==LoadBuffer) return;
    if(kind==Material) {
        ui::TextUnformatted("Composition");
        if(ui::Combo("##blend",&op.count,"Opaque\0Additive\0Alpha\0Premultiplied\0")) editGpu();
        if(op.count!=BlendOpaque)
            ui::TextWrapped("Draw after solids. Set particleOpacity in HLSL. Use softParticle(distance) to fade at intersections. Premultiplied RGB must include opacity.");
    }
    if(*defaults[kind] && keyButton("Edit HLSL",shaderOpen,V(-1,23))) shaderOpen=true;
    if(kind==SharedCode) return;
    if(kind==Pbd) ui::TextWrapped("%d elements at 90 Hz. Edit HLSL for solver details.",simulationCount(project.source[i]));
    std::string labels[4];
    auto params=project.source[i].find("// @params ");
    if(params!=std::string::npos) {
        std::istringstream names(project.source[i].substr(params+11,project.source[i].find('\n',params)-params-11));
        for(auto& label:labels) std::getline(names,label,'|');
    }
    const char* sim[]={"Pull scale","Bounce scale","Separation","Current"};
    const char* cam[]={"Radius","Azimuth (rad)","Height","Lens"};
    for(int j=0;j<4;j++) {
        ui::PushID(j);
        std::string label=kind==Camera?cam[j]:kind==Pbd && labels[j].empty()?sim[j]:labels[j];
        if(label.empty()) label=std::string("k.")+"xyzw"[j];
        float space=ui::GetContentRegionAvail().x;
        ui::AlignTextToFramePadding();
        ui::TextUnformatted(label.c_str());
        if(ui::CalcTextSize(label.c_str()).x+90<space) {
            ui::SameLine(std::max(ui::CalcTextSize(label.c_str()).x+18,space*.57f));
            ui::SetNextItemWidth(-1);
        }
        float minimum=kind==Camera && (j==0||j==3)?.1f:-100;
        if(ui::DragFloat("##value",op.arg+j,.01f,kind==Pbd?0.f:minimum,kind==Pbd?4.f:100.f,"%.3f",flags)) editGpu();
        if(kind!=Camera && kind!=Pbd) ui::SetItemTooltip("k.%c","xyzw"[j]);
        ui::PopID();
    }
    if(kind==Camera) {
        ui::TextUnformatted("Aim XYZ");
        if(ui::DragFloat3("##aim",op.aim,.01f,-100,100,"%.2f",flags)) editGpu();
        ui::TextUnformatted("Focus offset");
        if(ui::DragFloat("##focus",op.aim+3,.01f,-100,100,"%.2f",flags)) editGpu();
    }
    if(kind==Surface) {
        ui::TextDisabled("REPLACE SURFACE");
        if(ui::Button("Sphere")) {project.source[i]="return sphere(uv);";editGpu();}
        ui::SameLine();
        if(ui::Button("Torus")) {project.source[i]="return torus(uv,k.x);";op.arg[0]=.24f;editGpu();}
        if(ui::Button("Plane")) {project.source[i]="return float3(uv*2-1,0);";editGpu();}
        ui::SameLine();
        if(ui::Button("Cube")) {project.source[i]="float3 q=sphere(uv);\nreturn q/max(max(abs(q.x),abs(q.y)),abs(q.z));";editGpu();}
    }
}
#include "shader_ui.h"
