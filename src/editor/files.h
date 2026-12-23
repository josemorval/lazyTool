#include <commdlg.h>
#include "compiler.h"
static HWND owner;
static bool gpuPage=false, needsApply=false, shaderOpen=false;
static int gpuSelection=0;
#include "history.h"
static void selectScene() {
    
    gpuPage=needsApply=true;
    shaderOpen=gpuReady=false;
    gpuSelection=0;clip=-1;pass=0;
    gpuError.clear();
    bool pbd=gpuPage && hasPbd(project.gpu);
    if(pbd) for(int i=0;i<GSize;i++) if(project.gpu[i].kind==Pbd) {gpuSelection=i;break;}
    resetHistory();
    targets[0]=pbd?"Haze":"Energy";
    targets[7]=gpuPage && !pbd?"Control X":"Attraction";
    targets[8]=gpuPage && !pbd?"Control Y":"Bounce";
    targets[9]=gpuPage && !pbd?"Control Z":"Clouds";
    targets[10]=gpuPage && !pbd?"Control W":"Sun";
    if(gpuPage) for(const auto& src:project.source) if(src.starts_with("// @outputs ")) {
        static std::string names[5];
        std::istringstream labels(src.substr(12,src.find('\n')-12));
        for(int i=0;i<5;i++) {
            if(!std::getline(labels,names[i],'|')) break;
            if(!names[i].empty()) targets[i?i+6:0]=names[i].c_str();
        }
        break;
    }
}
static std::string path;
static char statusText[256];
static bool choose(std::string& file,bool writing) {
    char name[MAX_PATH]={};
    char folder[MAX_PATH]={};
    GetFullPathNameA("projects",MAX_PATH,folder,nullptr);
    OPENFILENAMEA dialog={};
    dialog.lStructSize=sizeof(dialog); dialog.hwndOwner=owner;
    dialog.lpstrFilter="lazyTool project\0*.project\0\0";
    dialog.lpstrInitialDir=folder;
    dialog.lpstrFile=name;dialog.nMaxFile=MAX_PATH;dialog.lpstrDefExt="project";
    dialog.Flags=OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(writing?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    if(!(writing?GetSaveFileNameA(&dialog):GetOpenFileNameA(&dialog))) return false;
    file=name;
    return true;
}
static bool save(bool as=false) {
    std::string dest=path;
    if((as || dest.empty()) && !choose(dest,true)) return false;
    auto tmp=dest+".tmp";
    if(!project.write(tmp.c_str()) || !MoveFileExA(tmp.c_str(),dest.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) {
        status="Save failed"; return false;
    }
    recordEdit(0);
    savedRevision=revision;
    dirty=false;path=dest;status="Saved";
    return true;
}
static bool confirmChange() {
    if(!dirty) return true;
    int a=MessageBoxA(owner,"Save changes to the current project?","lazyTool",MB_YESNOCANCEL);
    return a==IDNO || (a==IDYES && save());
}
static bool load(const std::string& file) {
    if(!project.read(file.c_str())) { status="Invalid project"; return false; }
    selected=22;selectScene();
    path=file;dirty=false;status="Loaded";clip=-1;
    cursor=project.lengthMs>27350?0.f:std::min(2.24f,project.duration());playing=false;pass=0;
    return true;
}
static bool openTemplate(const std::string& name,bool sample=false) {
    if(!load((sample?"samples/":"templates/")+name)) return false;
    path.clear();cursor=std::min(2.24f,project.duration()*.5f);status=sample?"Sample":"Template";
    return true;
}
static bool cameraTimeFree(int slot,int ms) {
    for(int i=GGrid;i<GSize;i++) if(i!=slot && project.gpu[i].kind && project.gpu[i].count==ms) return false;
    return true;
}
static void openFile() {
    std::string file;
    if(confirmChange() && choose(file,false)) load(file);
}
static int exportSize=0;
static bool exportFull=false,exportRequested=false;
static int playbackMode=0;
static const int exportWidths[]={1280,1600,1920,2560,3840};
static std::string dimensions(int width) {
    return std::to_string(width)+"x"+std::to_string(width*9/16);
}
static void resolutionCombo(const char* label,int& index) {
    ui::SetNextItemWidth(200);
    if(ui::BeginCombo(label,dimensions(exportWidths[index]).c_str())) {
        for(int i=0;i<int(std::size(exportWidths));++i) {
            if(ui::Selectable(dimensions(exportWidths[i]).c_str(),index==i)) index=i;
            if(index==i) ui::SetItemDefaultFocus();
        }
        ui::EndCombo();
    }
}
static bool exportSource=false;
#include "source_export.h"
static bool buildPlayer() {
    std::string source;
    if(!compileGraph(project,exportSource?&source:nullptr)) {
        status=gpuError.empty()?"Cannot write .build-cache/project.inc":"GPU graph error";
        if(!gpuError.empty()) std::ofstream(".build-cache/shader.log")<<gpuError;
        return false;
    }
    if(owner && !applyGpu(project)) {status="GPU graph error";return false;}
    STARTUPINFOA si={};si.cb=sizeof(si);
    PROCESS_INFORMATION process={};
    char cmd[256],shell[MAX_PATH];
    GetSystemDirectoryA(shell,MAX_PATH);
    strcat_s(shell,"\\cmd.exe");
    int width=exportWidths[exportSize];
    snprintf(cmd,sizeof cmd,"cmd.exe /d /c build.bat --player %d %d %d %d %d > .build-cache\\gpu.log 2>&1",
             width,width*9/16,int(exportFull),int(playbackMode==0),playbackMode>1?playbackMode-1:0);
    if(!CreateProcessA(shell,cmd,nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&process)) {
        status="Cannot start build";return false;
    }
    WaitForSingleObject(process.hProcess,INFINITE);
    DWORD code=1;
    GetExitCodeProcess(process.hProcess,&code);
    CloseHandle(process.hThread);CloseHandle(process.hProcess);
    std::string base=path.substr(path.find_last_of("/\\")+1);
    base=base.substr(0,base.find_last_of('.'));
    CreateDirectoryA("build/demos",nullptr);
    std::string exe="build/demos/"+base+".exe";
    if(code || !CopyFileA(".build-cache/compiled.exe",exe.c_str(),FALSE)) {
        status="Build failed - .build-cache/gpu.log";return false;
    }
    WIN32_FILE_ATTRIBUTE_DATA info={};
    GetFileAttributesExA(exe.c_str(),GetFileExInfoStandard,&info);
    snprintf(statusText,sizeof statusText,"%s  (%lu bytes)",exe.c_str(),info.nFileSizeLow);
    if(exportSource && !writeSourceBundle(base,width,exportFull,playbackMode,source)) {
        status="EXE built, source export failed";return false;
    }
    status=statusText;
    return true;
}
static const float* simulationCurve() {
    static std::vector<float> curve;
    static Node nodes[slots];
    static Clip clips[32];
    static MotionKey keys[KeyLimit];
    static int count,keyCount;
    static bool valid=false;
    if(!hasPbd(live)) return nullptr;
    int samples=int(project.duration()*float(SimHz))+3;
    if(!valid || curve.size()!=size_t(samples)*2 || keyCount!=project.keyCount || memcmp(keys,project.keys,sizeof keys) || count!=project.count || memcmp(nodes,project.grid,sizeof nodes) || memcmp(clips,project.clips,sizeof clips)) {
        curve.resize(size_t(samples)*2);
        for(int i=0;i<samples;i++) {
            auto values=project.evaluate(float(i)/float(SimHz));
            curve[2*i]=values[7];curve[2*i+1]=values[8];
        }
        keyCount=project.keyCount;memcpy(keys,project.keys,sizeof keys);
        memcpy(nodes,project.grid,sizeof nodes);memcpy(clips,project.clips,sizeof clips);count=project.count;valid=true;
    }
    return curve.data();
}
