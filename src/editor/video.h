#pragma once
// The editor saves a private snapshot. A separate process owns the D3D
// context and renders f/fps without depending on the interactive playhead.
static HANDLE videoJob=nullptr;
static std::string videoInput,videoOutput,videoNotice;
static int videoFPS=60,videoSize=2;
static long long videoFrames;
static long long frameCount(int ms,int fps) {return (1LL*ms*fps+999)/1000;}

static void startVideo() {
    char module[MAX_PATH];
    GetModuleFileNameA(nullptr,module,MAX_PATH);
    std::string base=path.empty()?"Untitled":path.substr(path.find_last_of("/\\")+1);
    base=base.substr(0,base.find_last_of('.'));
    CreateDirectoryA("build/exports",nullptr);
    std::string stem="build/exports/"+base+"_"+dimensions(exportWidths[videoSize])+"_"+std::to_string(videoFPS)+"fps";
    videoOutput=stem+".mp4";
    for(int version=2;GetFileAttributesA(videoOutput.c_str())!=INVALID_FILE_ATTRIBUTES;version++)
        videoOutput=stem+"_"+std::to_string(version)+".mp4";
    videoInput=".build-cache/movie_"+std::to_string(GetCurrentProcessId())+".project";
    if(!project.write(videoInput.c_str())) {videoNotice="Cannot save render snapshot";return;}
    std::string cmd="\""+std::string(module)+"\" --mp4 \""+videoInput+"\" "+std::to_string(videoFPS)+" \""+videoOutput+"\" "+std::to_string(exportWidths[videoSize]);
    STARTUPINFOA si={};si.cb=sizeof(si);
    PROCESS_INFORMATION pi={};
    if(!CreateProcessA(module,cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi)) {
        DeleteFileA(videoInput.c_str());videoNotice="Cannot launch render process";return;
    }
    CloseHandle(pi.hThread);
    videoFrames=frameCount(project.lengthMs,videoFPS);
    videoJob=pi.hProcess;
    videoNotice="Rendering "+videoOutput;
}
static void pollVideo() {
    if(!videoJob || WaitForSingleObject(videoJob,0)!=WAIT_OBJECT_0) return;
    DWORD code=1;
    GetExitCodeProcess(videoJob,&code);
    CloseHandle(videoJob);videoJob=nullptr;
    DeleteFileA(videoInput.c_str());
    DeleteFileA((videoInput+".progress").c_str());
    videoNotice=code==0?"Saved "+videoOutput:code==87?"FFmpeg not found on PATH":
        "MP4 export failed ("+std::to_string(code)+"). See .build-cache for logs.";
}
static void videoPanel() {
    ui::Separator();
    ui::TextDisabled("OFFLINE VIDEO   /   build/exports");
    ui::BeginDisabled(videoJob!=nullptr);
    resolutionCombo("Video resolution",videoSize);
    ui::SetNextItemWidth(130);
    ui::InputInt("Video FPS",&videoFPS);
    videoFPS=std::clamp(videoFPS,1,60);
    ui::Text("%lld frames   /   H.264 CRF 15   /   silent",frameCount(project.lengthMs,videoFPS));
    if(ui::Button("Export MP4")) startVideo();
    ui::EndDisabled();
    if(videoJob) {
        long long done=0;
        std::ifstream(videoInput+".progress")>>done;
        ui::ProgressBar(float(done)/float(videoFrames),V(310,0));
        ui::TextDisabled("Rendering a snapshot. You can close this panel.");
    }
    if(!videoNotice.empty()) ui::TextWrapped("%s",videoNotice.c_str());
}
