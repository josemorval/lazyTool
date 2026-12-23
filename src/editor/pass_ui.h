#pragma once
static int passOwner(int slot,int& role) {
    if(slot<0 || slot>=GGrid) return 0;
    auto& op=project.gpu[slot];
    if(op.kind==Filter && op.count<0 && op.count>=-8) {
        int parent=eventParent(project,slot);
        if(parent<0 || !opticalEvent(project.gpu[parent].count)) return 0;
        role=-op.count-1;
        return project.gpu[parent].count;
    }
    auto passes=passRoles(op.kind);
    if(passes.empty()) return 0;
    role=passes.back();
    return op.kind;
}
// A compact Call consumes one cell even when the pass library spans several levels.
static bool expandOptics(int slot,int original=-1) {
    int kind=original<0?project.gpu[slot].kind:project.gpu[original].count;
    std::vector<OpticalStep> steps;
    if(original>=0 && !readSteps(project,original,steps)) return false;
    auto passes=passRoles(kind);
    int def=-1;
    EventMap occupied;
    mapCalls(project,occupied);
    for(int row=0;row<GRows && def<0;row++)
        for(int col=0;col<GCols;col++) {
            int candidate=row*GCols+col;
            int last=candidate+int(passes.size())*GCols;
            if(last>=GGrid) continue;
            bool free=true;
            for(int j=candidate;j<=last+GCols && j<GGrid;j+=GCols)
                if(project.gpu[j].kind || occupied.call[j]>=0) free=false;
            if(free) {def=candidate;break;}
        }
    if(def<0) {status="No free vertical space for the pass event";return false;}
    createOp(project,def,EventDef);
    project.gpu[def].count=kind;
    for(int serial=1;;serial++) {
        snprintf(project.resource[def].data(),32,"optics%d",serial);
        bool taken=false;
        for(int i=0;i<GGrid;i++) if(i!=def && project.gpu[i].kind==EventDef &&
            project.resource[i]==project.resource[def]) taken=true;
        if(!taken) break;
    }
    project.stage[def]=std::string(gpuNames[kind])+" passes";
    int n=0;
    for(int role:passes) {
        int row=def+(++n)*GCols;
        createOp(project,row,Filter);
        project.gpu[row].count=-1-role;
        project.stage[row]=roles[role].name;
        project.source[row]=original>=0?steps[n-1].body:
            role==passes.back() && !project.source[slot].empty()?project.source[slot]:passDefault(kind,role);
        if(original>=0) {project.muted[row]=steps[n-1].builtin;project.stage[row]=steps[n-1].label;}
    }
    auto& op=project.gpu[slot];
    op.kind=EventCall;op.count=0;
    project.resource[slot]=project.resource[def];
    if(project.stage[slot].empty()) project.stage[slot]=gpuNames[kind];
    project.source[slot].clear();
    editGpu();selectCell(def);
    return true;
}
static void opticalButtons(int i,int kind) {
    if(passRoles(kind).empty()) return;
    if(ui::Button(opticalEvent(kind)?"Edit composite HLSL":"Edit HLSL")) shaderOpen=true;
    if(opticalEvent(kind) && eventParent(project,i)<0) {
        if(ui::Button("Expand to pass event")) expandOptics(i);
        ui::SetItemTooltip("Replace this node with a linked Call and expose each shader in a separate stack.");
    }
}
static bool togglePassStack(int def) {
    std::vector<OpticalStep> steps;
    if(!readSteps(project,def,steps)) {status="Restore the pass order before folding";return false;}
    int row=def;
    if(project.source[def].empty()) {
        std::ostringstream saved;
        for(auto& step:steps) saved<<step.builtin<<' '<<std::quoted(step.label)<<' '<<std::quoted(step.body)<<'\n';
        if(saved.str().size()>16383) {status="Pass sources exceed the folded size limit";return false;}
        project.source[def]=saved.str();
        for(size_t n=0;n<steps.size();n++) {row+=GCols;clearCell(project,row);}
    } else {
        EventMap occupied;
        mapCalls(project,occupied);
        int last=def+GCols*int(steps.size());
        for(int i=def+GCols;i<=last;i+=GCols)
            if(i>=GGrid || project.gpu[i].kind || occupied.call[i]>=0) {
                status="Move this event to a column with room below";return false;
            }
        if(last+GCols<GGrid && project.gpu[last+GCols].kind && project.gpu[last+GCols].kind!=EventDef) {
            status="Leave an empty row after the last pass";return false;
        }
        for(auto& step:steps) {
            row+=GCols;createOp(project,row,Filter);
            project.gpu[row].count=-1-step.role;
            project.stage[row]=step.label;project.source[row]=step.body;project.muted[row]=step.builtin;
        }
        project.source[def].clear();
    }
    editGpu();return true;
}
