#pragma once

// Keep user edits to earlier exports. Each snapshot is a standalone source tree.
static bool writeSourceBundle(const std::string& base,int width,bool full,int mode,const std::string& source) {
    std::string dir="build/demos/"+base+"_source";
    for(int version=2;!CreateDirectoryA(dir.c_str(),nullptr);++version) {
        if(GetLastError()!=ERROR_ALREADY_EXISTS) return false;
        dir="build/demos/"+base+"_source_"+std::to_string(version);
    }
    if(!CreateDirectoryA((dir+"/src").c_str(),nullptr)) return false;
    if(!CreateDirectoryA((dir+"/src/editor").c_str(),nullptr)) return false;
    for(const char* file:{"editor/wire.h","demo.c","fx.h","gpu_types.h","gpu_runtime.h","motion.h",
                          "simulation.h","sun.h","player_graph.h","player_hud.h","pack.c","scene.hlsl"}) {
        std::string src=std::string("src/")+file;
        if(!CopyFileA(src.c_str(),(dir+"/"+src).c_str(),TRUE)) return false;
    }
    auto write=[&](const char* name,const std::string& contents) {
        std::ofstream out(dir+"/"+name,std::ios::binary);
        out<<contents;
        out.close();
        return !out.fail();
    };
    // Same HLSL bytes passed to MSZIP by compileGraph, before compression.
    std::ifstream input(".build-cache/project.inc");
    std::string data((std::istreambuf_iterator<char>(input)),{});
    auto start=data.find("static unsigned char gpuSource[");
    if(start==std::string::npos || !write("src/project.inc",data.substr(0,start)+
        "#include \"production.inc\"\n")) return false;

    // A compressed player stream can contain several translation units.
    // Keep the 3-byte headers out of editable text files.
    size_t pos=source.find('\0');
    if(!write("src/production.hlsl",source.substr(0,pos))) return false;
    std::string join="copy /b /y src\\production.hlsl";
    while(pos!=std::string::npos) {
        if(source.size()-pos<3) return false;
        int cell=(unsigned char)source[pos+1],role=(unsigned char)source[pos+2];
        std::string stem="pass_"+cellName(cell)+"_"+std::to_string(role);
        auto end=source.find('\0',pos+3);
        if(!write(("src/"+stem+".tag").c_str(),source.substr(pos,3)) ||
           !write(("src/"+stem+".hlsl").c_str(),source.substr(pos+3,end-pos-3))) return false;
        join+="+src\\"+stem+".tag+src\\"+stem+".hlsl";
        pos=end;
    }
    std::ifstream packInput("src/pack.c");
    std::string pack((std::istreambuf_iterator<char>(packInput)),{});
    auto gpuFile=pack.find("src/production.hlsl");
    if(gpuFile==std::string::npos) return false;
    pack.replace(gpuFile,19,".build-cache/combined.hlsl");
    if(!write("src/pack.c",pack)) return false;

    std::ifstream build("build.bat");
    std::string line,script="@echo off\r\nsetlocal\r\ncd /d \"%~dp0\"\r\n";
    bool player=false;
    while(std::getline(build,line)) {
        if(line==":player") { player=true; continue; }
        if(!player) continue;
        if(line=="attrib +h .build-cache") {
            script+=line+"\r\n"+join+" .build-cache\\combined.hlsl\r\nif errorlevel 1 exit /b 1\r\n";
            continue;
        }
        if(line.starts_with("cl ") && line.find("pack.c")!=std::string::npos)
            line.insert(3,"/DSOURCE_BUILD ");
        if(line.starts_with("if not \"%~5\"")) {
            line="set \"PLAYER_FLAGS=/DWIDTH="+std::to_string(width)+" /DHEIGHT="+std::to_string(width*9/16)
                +" /DPLAYER_FULL="+std::to_string(int(full))+" /DPLAYER_KEYS="+std::to_string(int(mode==0))
                +" /DPLAYER_END="+std::to_string(mode>1?mode-1:0)+"\"";
        }
        if(line.starts_with("if not \"%~6\"")) continue;
        script+=line+"\r\n";
    }
    if(!player || !write("build.bat",script+"copy /y .build-cache\\compiled.exe demo.exe\r\n")) return false;
    if(!write("README.md",
        "# Standalone demo source\n\nRun build.bat with Visual Studio C++ x86 tools and the Windows SDK installed. "
        "It writes demo.exe. No editor or project file is needed.\n\n"
        "1. Start at entry in src/demo.c for the frame loop and playback.\n"
        "2. Read src/project.inc for timing, camera cuts (milliseconds), and node parameters. "
        "src/gpu_types.h defines their layout.\n"
        "3. Follow applyProject in src/player_graph.h and renderGraph in src/gpu_runtime.h.\n"
        "4. Edit src/production.hlsl for the scene. The #line markers match editor cells. "
        "src/scene.hlsl contains shared rendering and post effects. Custom passes are in pass_CELL_ROLE.hlsl. Keep the matching .tag files.\n"
        "5. src/pack.c compresses both shaders during each build. Files in .build-cache are generated.\n")) return false;
    snprintf(statusText,sizeof statusText,"EXE + %s",dir.c_str());
    return true;
}

