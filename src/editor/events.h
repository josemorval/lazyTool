#pragma once
// Expansion preserves the slot addresses used by shaders, snapshots and the GPU monitor.
struct EventMap {
    int origin[GGrid],call[GGrid],last[GGrid];
    EventMap() {
        for(int i=0;i<GGrid;i++) {origin[i]=last[i]=i;call[i]=-1;}
    }
};
inline EventMap eventMap;
inline int definitionFor(const Project& p,int slot) {
    for(int i=0;i<GGrid;i++)
        if(p.gpu[i].kind==EventDef && !strcmp(p.resource[i].data(),p.resource[slot].data())) return i;
    return -1;
}
struct OpticalStep {
    int role;
    std::string label,body;
    bool builtin;
};
inline bool readSteps(const Project& p,int def,std::vector<OpticalStep>& steps) {
    if(def<0 || def>=GGrid || p.gpu[def].kind!=EventDef || !opticalEvent(p.gpu[def].count)) return false;
    bool folded=!p.source[def].empty();
    std::istringstream saved(p.source[def]);
    int row=def;
    for(int role:passRoles(p.gpu[def].count)) {
        OpticalStep step{role};
        if(folded) {
            if(!(saved>>step.builtin>>std::quoted(step.label)>>std::quoted(step.body)) ||
               step.label.size()>63 || step.label.find_first_of("\r\n")!=std::string::npos) return false;
        } else {
            row+=GCols;
            if(row>=GGrid || p.gpu[row].kind!=Filter || p.gpu[row].count!=-role-1) return false;
            step.label=p.stage[row];step.body=p.source[row];step.builtin=p.muted[row];
        }
        steps.push_back(std::move(step));
    }
    return true;
}
inline int eventParent(const Project& p,int i) {
    if(i>=GGrid || !p.gpu[i].kind || p.gpu[i].kind==EventDef) return -1;
    for(i-=GCols;i>=0 && p.gpu[i].kind;i-=GCols)
        if(p.gpu[i].kind==EventDef) return opticalEvent(p.gpu[i].count) && !p.source[i].empty()?-1:i;
    return -1;
}
// Layout is derived from the document, even while a shader is invalid.
inline bool mapCalls(const Project& p,EventMap& map,int* conflict=nullptr) {
    bool fits=true;
    for(int i=0;i<GGrid;i++) if(p.gpu[i].kind==EventCall && !p.muted[i]) {
        int def=definitionFor(p,i);
        if(def<0 || p.muted[def]) continue;
        if(opticalEvent(p.gpu[def].count)) continue;
        int dest=i;
        for(int j=def+GCols;j<GGrid && p.gpu[j].kind && p.gpu[j].kind!=EventDef;j+=GCols) {
            if(p.muted[j]) continue;
            if(dest>=GGrid || (dest!=i && p.gpu[dest].kind)) {
                if(conflict && fits) *conflict=i;
                fits=false;break;
            }
            map.origin[dest]=j;map.call[dest]=i;map.last[i]=dest;
            dest+=GCols;
        }
    }
    return fits;
}
inline bool generate(const Project& p,std::string& code,GpuOp* ops,EventMap* mapping=nullptr) {
    bool found=false;
    for(int i=0;i<GGrid;i++) if(p.gpu[i].kind==EventDef || p.gpu[i].kind==EventCall) {found=true;break;}
    if(!found) return generateFlat(p,code,ops);
    Project flat=p;
    auto fail=[](int i,const std::string& msg) {gpuError=cellName(i)+" / "+msg;return false;};
    for(int i=0;i<GGrid;i++) if(p.gpu[i].kind==EventDef) {
        if(!p.resource[i][0]) return fail(i,"Name the event.");
        if(definitionFor(p,i)!=i) return fail(i,"Duplicate event name.");
        flat.gpu[i]={};
        if(opticalEvent(p.gpu[i].count)) {
            std::vector<OpticalStep> steps;
            if(!readSteps(p,i,steps)) return fail(i,"Restore the pass order for this optical event.");
            if(!p.source[i].empty()) continue;
            int row=i+GCols*int(steps.size());
            if(row+GCols<GGrid && p.gpu[row+GCols].kind && p.gpu[row+GCols].kind!=EventDef)
                return fail(i,"Leave one empty row after the last optical pass.");
        }
        for(int j=i+GCols;j<GGrid && p.gpu[j].kind && p.gpu[j].kind!=EventDef;j+=GCols) {
            if(p.gpu[j].kind==EventCall) return fail(j,"Nested calls are unsupported. Leave an empty row after the event.");
            flat.gpu[j]={};
        }
    }
    for(int i=0;i<GGrid;i++) if(p.gpu[i].kind==EventCall) {
        flat.gpu[i]={};
        if(p.muted[i]) continue;
        int def=definitionFor(p,i);
        if(def<0) return fail(i,"Select an existing event.");
        int kind=p.gpu[def].count;
        if(opticalEvent(kind) && !p.muted[def]) {
            flat.gpu[i]=p.gpu[i];
            flat.gpu[i].kind=kind;
            flat.gpu[i].ease=p.source[def].empty()?def+1:0;
            flat.gpu[i].count=0;
            flat.source[i].clear();
        }
    }
    EventMap layout;
    int conflict=-1;
    if(!mapCalls(p,layout,&conflict))
        return fail(conflict,"Leave room below Call for the event stack. Move it or clear the following cells.");
    for(int i=0;i<GGrid;i++) if(layout.call[i]>=0) {
        int src=layout.origin[i];
        flat.gpu[i]=p.gpu[src];
        flat.muted[i]=false;
        flat.source[i]=p.source[src];
        flat.resource[i]=p.resource[src];
    }
    // Lower an iterative call to one physical stack. The dispatch loop lives in
    // the player too. No extra grid slots or shader copies per iteration.
    for(int i=0;i<GGrid;i++) if(layout.call[i]>=0) {
        int start=layout.call[i];
        const auto& call=p.gpu[start];
        if(call.count<0 || call.count>MaxEventIterations) return fail(start,"Iterations must be 1 to 128.");
        if(call.count>1 || call.aim[0]!=0) {
            if(flat.gpu[i].kind!=Modify) return fail(start,"Only Transform stacks can repeat or write back.");
            if(call.aim[0]!=0 && (start<GCols || flat.muted[start-GCols] || flat.gpu[start-GCols].kind!=Feedback))
                return fail(start,"Place Call directly below Feedback to write back.");
        }
        if(flat.gpu[i].kind==Modify)
            flat.source[i]="uint loopIndex=(uint)passData.w, loopCount="+std::to_string(std::max(1,call.count))+"u;\n#line 1\n"+flat.source[i];
    }
    if(!generateFlat(flat,code,ops)) return false;
    for(int i=0;i<GGrid;i++) if(ops[i].kind==Modify) {
        // Transform has no aim controls. Reserve these lanes for runtime loop metadata.
        if(layout.call[i]==i && (p.gpu[i].count>1 || p.gpu[i].aim[0]!=0)) {
            ops[i].aim[1]=float(std::max(1,p.gpu[i].count));
            ops[i].aim[2]=float(layout.last[i]);
            ops[i].aim[3]=p.gpu[i].aim[0];
        }
    }
    for(int i=0;i<GGrid;i++) if(p.gpu[i].kind==EventCall && opticalEvent(ops[i].kind)) {
        std::vector<OpticalStep> steps;
        if(!readSteps(p,definitionFor(p,i),steps)) return fail(i,"Invalid optical event.");
        for(auto& step:steps) if(!step.builtin) appendPass(code,i,ops[i].kind,step.role,step.body);
    }
    if(mapping) *mapping=layout;
    return true;
}
