#pragma once
#include <bitset>
#include <deque>

static std::bitset<GGrid> marked;
static int anchor=0,paramAnchor=0;
static std::bitset<GGrid> paramMarks;
static unsigned documentId=0;
static void selectCell(int i) {
    anchor=gpuSelection=i;
    marked.reset();
    if(i<GGrid) marked.set(i);
    clip=-1;
}

// Keep UI state and renderer resources outside the document history.
static std::deque<Project> history;
static int revision=0,savedRevision=0;
static ImGuiID gesture=0;
static void resetHistory() {
    documentId++;paramMarks.reset();paramMarks.set(selected);paramAnchor=selected;
    history.clear();
    history.push_back(project);
    revision=savedRevision=0;
    gesture=0;
    selectCell(gpuSelection);
}
static bool sameGpu(const Project& a,const Project& b) {
    return !memcmp(a.gpu,b.gpu,sizeof a.gpu) && !memcmp(a.muted,b.muted,sizeof a.muted)
        && std::equal(a.resource,a.resource+GSize,b.resource)
        && std::equal(a.source,a.source+GSize,b.source);
}
static bool sameDocument(const Project& a,const Project& b) {
    return a.stage==b.stage && a.keyCount==b.keyCount && !memcmp(a.keys,b.keys,a.keyCount*sizeof(MotionKey)) && a.lengthMs==b.lengthMs && a.count==b.count &&
        a.dofQuality==b.dofQuality && !memcmp(a.fx,b.fx,sizeof a.fx) && std::equal(a.grid,a.grid+slots,b.grid) &&
        !memcmp(a.clips,b.clips,a.count*sizeof(Clip)) && sameGpu(a,b);
}
static void recordEdit(ImGuiID active) {
    if(active!=gesture) gesture=0;
    if(!dirty) return;
    if(sameDocument(project,history[revision])) {
        dirty=revision!=savedRevision;
        return;
    }
    if(!gesture || revision==savedRevision) {
        if(savedRevision>revision) savedRevision=-1;
        history.resize(revision+1);
        history.push_back(project);
        ++revision;
        if(history.size()>65) {
            history.pop_front();
            --revision;
            if(savedRevision>=0) --savedRevision;
        }
    } else history[revision]=project;
    gesture=active;
}
static bool canStep(int delta) {
    return revision+delta>=0 && revision+delta<int(history.size());
}
static void stepHistory(int delta) {
    if(!canStep(delta)) return;
    gesture=0;
    revision+=delta;
    if(!sameGpu(project,history[revision]) || project.lengthMs!=history[revision].lengthMs) needsApply=true;
    cursor=std::min(cursor,history[revision].duration());
    project=history[revision];
    dirty=revision!=savedRevision;
    if(clip>=project.count) clip=-1;
    if(gpuSelection>=GGrid && !project.gpu[gpuSelection].kind) selectCell(0);
    status=delta<0?"Undo":"Redo";
}
