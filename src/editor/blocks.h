#pragma once
#include <vector>
#include <map>
#include <set>
#include <cctype>

using CellMask=std::bitset<GGrid>;
struct CopiedCell {
    int index;
    Node scalar;
    GpuOp op;
    std::array<char,32> resource;
    std::string source;
    bool muted;
    std::string stage;
};
struct Block {
    bool gpu=false;
    int x=0,y=0;
    std::vector<CopiedCell> cells;
    bool empty() const {return cells.empty();}
};
static Block clipboard;
static EventMap layoutMap;
static int stride() {return gpuPage?int(GCols):columns;}
static int capacity() {return gpuPage?int(GGrid):slots;}
static int& focusCell() {return gpuPage?gpuSelection:selected;}
static int& gridAnchor() {return gpuPage?anchor:paramAnchor;}
static CellMask& selection() {return gpuPage?marked:paramMarks;}
static bool occupied(const Project& p,int i) {return gpuPage?p.gpu[i].kind!=0:p.grid[i].kind!=0;}
static bool gridActive() {return clip<0 && focusCell()<capacity();}
static void pick(int i) {
    if(gpuPage) selectCell(i);
    else {paramMarks.reset();paramMarks.set(i);selected=paramAnchor=i;clip=-1;}
}
static void extendSelection(int i,bool range,bool toggle) {
    int w=stride(),a=gridAnchor();
    auto& mask=selection();
    if(a>=capacity() || (!range && !toggle) || clip>=0) {pick(i);return;}
    if(range) {
        if(!toggle) mask.reset();
        for(int y=std::min(a/w,i/w);y<=std::max(a/w,i/w);y++)
            for(int x=std::min(a%w,i%w);x<=std::max(a%w,i%w);x++) mask.set(y*w+x);
    } else {
        if(mask.count()>1 || !mask[i]) mask.flip(i);
        if(!mask[i]) for(int j=0;j<capacity();j++) if(mask[j]) {i=j;break;}
        gridAnchor()=i;
    }
    focusCell()=i;
}
static CellMask realSelection() {
    CellMask mask=selection();
    if(gpuPage) {
        EventMap map;mapCalls(project,map);
        for(int i=0;i<GGrid;i++) if(mask[i] && map.call[i]>=0) mask.set(map.call[i]);
    }
    return mask;
}
static Block snapshot() {
    Block result;
    result.gpu=gpuPage;
    int w=stride();
    result.x=w;result.y=capacity()/w;
    auto mask=realSelection();
    for(int i=0;i<capacity();i++) if(mask[i] && occupied(project,i)) {
        result.x=std::min(result.x,i%w);result.y=std::min(result.y,i/w);
        result.cells.push_back({i,gpuPage?Node{}:project.grid[i],project.gpu[i],project.resource[i],
                                project.source[i],project.muted[i],project.stage[i]});
    }
    return result;
}
static bool copyBlock() {
    auto b=snapshot();
    if(b.empty()) {status="Select operators first";return false;}
    clipboard=std::move(b);status="Operators copied";
    return true;
}
static void clearCell(Project& p,int i) {
    if(!gpuPage) {p.grid[i]={};return;}
    p.gpu[i]={};p.muted[i]=false;p.resource[i]={};p.source[i].clear();p.stage[i].clear();
}
static void swapCells(Project& p,int a,int b) {
    if(!gpuPage) {std::swap(p.grid[a],p.grid[b]);return;}
    std::swap(p.gpu[a],p.gpu[b]);std::swap(p.resource[a],p.resource[b]);
    std::swap(p.stage[a],p.stage[b]);std::swap(p.source[a],p.source[b]);std::swap(p.muted[a],p.muted[b]);
}
// Resource definitions are unique. Change only identifiers owned by the copied block.
static int family(int k) {
    return k==EventDef || k==EventCall?1:k==Store || k==Recall?2:k==Canvas || k==Snapshot?3:0;
}
static bool defines(int k) {return family(k) && k!=EventCall && k!=Recall;}
static void renameCopies(Block& block) {
    std::set<std::string> used[4];
    std::map<std::string,std::string> names[4],tokens;
    auto reserve=[&](int k,const char* name){if(defines(k)) used[family(k)].insert(name);};
    for(int i=0;i<GGrid;i++) reserve(project.gpu[i].kind,project.resource[i].data());
    for(const auto& item:block.cells) if(defines(item.op.kind)) {
        int f=family(item.op.kind);
        std::string old=item.resource.data(),name=old;
        if(old.empty()) continue;
        int seq=1;
        while(used[f].count(name)) {
            std::string suffix="_"+std::to_string(++seq);
            name=old.substr(0,31-suffix.size())+suffix;
        }
        used[f].insert(name);
        if(name==old) continue;
        names[f][old]=name;
        if(f>1) {
            std::string prefix=f==2?"buf_":"tex_";
            tokens[prefix+old]=prefix+name;
        }
    }
    for(auto& item:block.cells) {
        auto& table=names[family(item.op.kind)];
        auto it=table.find(item.resource.data());
        if(it!=table.end()) {
            item.resource={};
            std::copy(it->second.begin(),it->second.end(),item.resource.begin());
        }
        if(tokens.empty()) continue;
        auto& src=item.source;
        for(size_t a=0;a<src.size();) {
            size_t b=a;
            while(b<src.size() && (std::isalnum((unsigned char)src[b]) || src[b]=='_')) ++b;
            if(b==a) {++a;continue;}
            auto found=tokens.find(src.substr(a,b-a));
            if(found==tokens.end()) a=b;
            else {src.replace(a,b-a,found->second);a+=found->second.size();}
        }
    }
}
struct Placement {
    CellMask targets;
    int swap=-1;
    const char* error=nullptr;
};
// Build a complete candidate before touching the document, including overlapping moves.
static Placement planBlock(const Block& b,int dx,int dy,bool moving,Project& next) {
    Placement plan;
    int w=stride(),delta=dy*w+dx;
    if(b.empty() || b.gpu!=gpuPage) {plan.error="Clipboard belongs to another panel";return plan;}
    for(auto& cell:b.cells) {
        int x=cell.index%w+dx,y=cell.index/w+dy;
        if(x<0 || y<0 || x>=w || y>=capacity()/w) {plan.error="Outside grid";return plan;}
        plan.targets.set(cell.index+delta);
    }
    next=project;
    if(moving && b.cells.size()==1 && occupied(project,b.cells[0].index+delta)) {
        plan.swap=b.cells[0].index+delta;
        swapCells(next,b.cells[0].index,plan.swap);
    } else {
        if(moving) for(auto& cell:b.cells) clearCell(next,cell.index);
        for(const auto& cell:b.cells) {
            int i=cell.index+delta;
            if(occupied(next,i)) {plan.error="Destination occupied";return plan;}
            if(!gpuPage) {next.grid[i]=cell.scalar;continue;}
            next.gpu[i]=cell.op;next.source[i]=cell.source;next.stage[i]=cell.stage;next.resource[i]=cell.resource;next.muted[i]=cell.muted;
            if(cell.source.size()>16383) {plan.error="Shader too long";return plan;}
            if(cell.op.kind==LoadBuffer && dx) for(const auto& src:b.cells)
                if(src.index%w==cell.op.count) {next.gpu[i].count+=dx;break;}
        }
    }
    if(gpuPage) {
        EventMap map,old;
        if(!mapCalls(next,map) && mapCalls(project,old)) plan.error="Space reserved for Call";
    }
    return plan;
}
static void finishEdit() {
    if(gpuPage) editGpu();else dirty=true;
    recordEdit(0);
}
static bool transfer(Block b,int dx,int dy,bool moving,int focus=-1) {
    if(!moving && b.gpu) renameCopies(b);
    Project next;
    auto plan=planBlock(b,dx,dy,moving,next);
    if(plan.error) {status=plan.error;return false;}
    project=std::move(next);
    int target=(focus<0?b.cells.front().index:focus)+dy*stride()+dx;
    pick(target);selection()=plan.targets;
    finishEdit();
    status=moving?"Operators moved":"Operators pasted";return true;
}
static bool pasteBlock() {
    if(!gridActive() || clipboard.empty()) return false;
    int dest=focusCell();
    return transfer(clipboard,dest%stride()-clipboard.x,dest/stride()-clipboard.y,false);
}
static void changeBlock(bool bypass) {
    auto b=snapshot();
    if(b.empty()) return;
    bool mute=false;
    for(const auto& cell:b.cells) if(gpuPage?!cell.muted:cell.scalar.enabled) mute=true;
    for(const auto& cell:b.cells) {
        int i=cell.index;
        if(!bypass) clearCell(project,i);
        else if(gpuPage) project.muted[i]=mute;
        else project.grid[i].enabled=!mute;
    }
    finishEdit();
}
static void blockMenu() {
    if(ui::MenuItem("Copy operators","Ctrl+C")) copyBlock();
    if(ui::MenuItem("Cut operators","Ctrl+X") && copyBlock()) changeBlock(false);
    if(ui::MenuItem("Paste here","Ctrl+V",false,!clipboard.empty() && clipboard.gpu==gpuPage)) pasteBlock();
    if(ui::MenuItem("Toggle bypass","B")) changeBlock(true);
    if(ui::MenuItem("Delete operators","Del")) changeBlock(false);
}
static void editMenu() {
    if(!ui::BeginMenu("Edit")) return;
    if(ui::MenuItem("Undo","Ctrl+Z",false,canStep(-1))) stepHistory(-1);
    if(ui::MenuItem("Redo","Ctrl+Y",false,canStep(1))) stepHistory(1);
    ui::Separator();
    ui::BeginDisabled(!gridActive());
    blockMenu();
    ui::EndDisabled();
    ui::EndMenu();
}
static void blockKeys() {
    auto& io=ui::GetIO();
    if(!gridActive() || io.WantTextInput || ui::IsAnyItemActive() ||
       !ui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows)) return;
    if(io.KeyCtrl) {
        if(ui::IsKeyPressed(ImGuiKey_A,false)) {
            selection().reset();
            for(int i=0;i<capacity();i++) if(occupied(project,i)) selection().set(i);
        }
        if(ui::IsKeyPressed(ImGuiKey_C,false)) copyBlock();
        if(ui::IsKeyPressed(ImGuiKey_X,false) && copyBlock()) changeBlock(false);
        if(ui::IsKeyPressed(ImGuiKey_V,false)) pasteBlock();
    } else {
        if(ui::IsKeyPressed(ImGuiKey_Delete,false)) changeBlock(false);
        if(ui::IsKeyPressed(ImGuiKey_B,false)) changeBlock(true);
    }
}
#include "grid_input.h"
static int testEdits() {
    if(!load("projects/Flux.project")) return 40;
    selectCell(0);
    extendSelection(GCols+1,true,false);
    if(marked.count()!=4) return 41;
    extendSelection(1,false,true);
    if(marked.count()!=3 || !copyBlock()) return 42;
    selectCell(GGrid-1);
    pasteBlock();
    if(!sameDocument(project,history.front())) return 43;
    selectCell(3);
    pasteBlock();
    recordEdit(0);
    if(project.stage[3]!=project.stage[0] || revision!=1 || marked.count()!=3 || project.resource[3]==project.resource[0] ||
       project.source[GCols+3].find("tex_spectrum_2")==std::string::npos || project.gpu[4].kind) return 44;
    selectCell(2);
    changeBlock(false);
    recordEdit(0);
    pasteBlock();
    if(!sameDocument(project,history.back())) return 45;
    stepHistory(-1);
    stepHistory(-1);
    if(dirty || !sameDocument(project,history.front())) return 46;
    stepHistory(1);
    savedRevision=revision;
    dirty=false;
    selectCell(3);
    changeBlock(true);
    recordEdit(0);
    if(!project.muted[3] || canStep(1)) return 47;
    stepHistory(-1);
    if(dirty || project.muted[3]) return 48;
    for(int i=1;i<=5;i++) {project.fx[0]=float(i);dirty=true;recordEdit(23);}
    if(revision!=2 || project.fx[0]!=5) return 49;
    stepHistory(-1);
    if(dirty || project.fx[0]==5) return 50;
    for(int i=0;i<80;i++) {project.fx[0]=float(i);dirty=true;recordEdit(0);}
    if(history.size()!=65 || savedRevision!=-1) return 51;
    if(!load("projects/Vesper.project") || canStep(-1) || canStep(1) || dirty) return 52;
    return 0;
}
