#pragma once
// Send deterministic, tightly packed RGBA frames to an encoder via redirected stdout.
static int exportFrames(ID3D11Device* dev,ID3D11DeviceContext* ctx,int fps,int width=exportWidths[0],HANDLE pipe=nullptr) {
    if(fps<1 || fps>60 || !load(__argv[2])) return 80;
    if(!applyGpu(project)) {std::ofstream(".build-cache/export.log")<<gpuError;return 81;}
    previewFx(project.fx,project.duration(),project.dofQuality);
    ID3D11Texture2D* copy=nullptr;
    auto handle=pipe?pipe:GetStdHandle(STD_OUTPUT_HANDLE);
    const int height=width*9/16,rowBytes=width*8;
    std::vector<char> pixels(rowBytes*height);
    for(long long f=0;f*1000<1LL*fps*project.lengthMs;f++) {
        float t=float(double(f)/fps);
        auto view=preview(t,project.evaluate(t).data(),0,simulationCurve(),live);
        if(!view) return 83;
        ID3D11Resource* src;
        view->GetResource(&src);
        if(!copy) {
            D3D11_TEXTURE2D_DESC desc;
            static_cast<ID3D11Texture2D*>(src)->GetDesc(&desc);
            if(desc.Width!=UINT(width) || desc.Height!=UINT(height) || desc.Format!=DXGI_FORMAT_R16G16B16A16_FLOAT) {src->Release();return 84;}
            desc.Usage=D3D11_USAGE_STAGING;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
            desc.BindFlags=desc.MiscFlags=0;
            if(FAILED(dev->CreateTexture2D(&desc,nullptr,&copy))) return 84;
        }
        ctx->CopyResource(copy,src);src->Release();
        D3D11_MAPPED_SUBRESOURCE map;
        if(FAILED(ctx->Map(copy,0,D3D11_MAP_READ,0,&map))) return 85;
        // The editor output is RGBA16F.
        for(int y=0;y<height;y++) memcpy(pixels.data()+y*rowBytes,(char*)map.pData+y*map.RowPitch,rowBytes);
        ctx->Unmap(copy,0);
        if(pipe && !strncmp(__argv[2],".build-cache/movie_",19) && f%fps==0) std::ofstream(std::string(__argv[2])+".progress")<<f;
        DWORD sent;
        if(!WriteFile(handle,pixels.data(),(DWORD)pixels.size(),&sent,nullptr) || sent!=pixels.size()) return 86;
    }
    copy->Release();return 0;
}

// Feed raw half floats to FFmpeg without invoking a shell or creating frame files.
static int exportMp4(ID3D11Device* dev,ID3D11DeviceContext* ctx,int fps,const char* dest,int width) {
    char exe[MAX_PATH];
    DWORD len=SearchPathA(nullptr,"ffmpeg.exe",nullptr,MAX_PATH,exe,nullptr);
    if(!len || len>=MAX_PATH) return 87;
    if(fps<1 || fps>60 || strchr(dest,'"')) return 80;
    SECURITY_ATTRIBUTES sa={sizeof(sa),nullptr,TRUE};
    HANDLE readPipe=nullptr,writePipe=nullptr;
    if(!CreatePipe(&readPipe,&writePipe,&sa,0)) return 88;
    if(!SetHandleInformation(writePipe,HANDLE_FLAG_INHERIT,0)) {
        CloseHandle(readPipe);CloseHandle(writePipe);return 88;
    }
    std::string tag=std::to_string(GetCurrentProcessId());
    std::string logName=".build-cache/video_"+tag+".log";
    HANDLE log=CreateFileA(logName.c_str(),GENERIC_WRITE,FILE_SHARE_READ,&sa,CREATE_ALWAYS,0,nullptr);
    STARTUPINFOA si={};si.cb=sizeof(si);si.dwFlags=STARTF_USESTDHANDLES;
    si.hStdInput=readPipe;si.hStdOutput=si.hStdError=log;
    PROCESS_INFORMATION pi={};
    std::string temp=std::string(dest)+"."+tag+".partial.mp4";
    std::string cmd="ffmpeg.exe -nostdin -n -v error -f rawvideo -pix_fmt rgbaf16le -video_size "+dimensions(width)+" -framerate "+
        std::to_string(fps)+" -i pipe:0 -an -c:v libx264 -preset medium -crf 15 -pix_fmt yuv420p -movflags +faststart \""+temp+"\"";
    bool launched=log!=INVALID_HANDLE_VALUE && CreateProcessA(exe,cmd.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi);
    CloseHandle(readPipe);
    if(log!=INVALID_HANDLE_VALUE) CloseHandle(log);
    if(!launched) {CloseHandle(writePipe);return 88;}
    CloseHandle(pi.hThread);
    int result=exportFrames(dev,ctx,fps,width,writePipe);
    CloseHandle(writePipe);
    WaitForSingleObject(pi.hProcess,INFINITE);
    DWORD code=1;
    GetExitCodeProcess(pi.hProcess,&code);
    CloseHandle(pi.hProcess);
    if(result || code || !MoveFileA(temp.c_str(),dest)) {
        DeleteFileA(temp.c_str());
        return result?result:89;
    }
    DeleteFileA(logName.c_str());
    return 0;
}
