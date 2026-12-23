#pragma once
#include <cctype>
#include <string_view>
static ImFont* mono=nullptr;
#include "notes.h"
static ImU32 tokenColor(std::string_view word,char next) {
    constexpr ImU32 type=cyan,keyword=pink;
    if(word=="return" || word=="for" || word=="if" || word=="else" || word=="break" || word=="continue" ||
       word=="struct" || word=="while" || word=="static" || word=="const" || word=="inout" || word=="groupshared") return keyword;
    if(word.starts_with("float") || word.starts_with("uint") || word=="int" || word=="bool" ||
       word=="Body" || word=="Item" || word=="void") return type;
    if(next=='(') return green;
    if(word=="time" || word=="k" || word=="controls" || word=="effects" || word=="pbdParams" ||
       word=="item" || word=="uv" || word=="id" || word=="light" || word=="width") return IM_COL32(252,201,125,255);
    return IM_COL32(215,225,238,255);
}

// Keep ImGui's text handling, selection and caret. Paint tokens in the same child viewport.
static bool codeInput(int index,char* buf,size_t cap,float height) {
    if(mono) ui::PushFont(mono,16);
    const auto id=ui::GetID("##code");
    auto* parent=ui::GetCurrentWindow();
    V top=ui::GetCursorScreenPos();
    float lineHeight=ui::GetFontSize();
    ui::SetCursorPosX(ui::GetCursorPosX()+48);
    ui::PushStyleColor(ImGuiCol_FrameBg,ink);
    ui::PushStyleColor(ImGuiCol_Text,IM_COL32(0,0,0,0));
    ui::PushStyleColor(ImGuiCol_InputTextCursor,IM_COL32_WHITE);
    bool changed=ui::InputTextMultiline("##code",buf,cap,V(-1,height),ImGuiInputTextFlags_AllowTabInput);
    ui::PopStyleColor(3);
    if(parent->DC.ChildWindows.empty() || parent->DC.ChildWindows.back()->ChildId!=id) {
        if(mono) ui::PopFont();
        return changed;
    }
    auto* child=parent->DC.ChildWindows.back();
    auto* state=ui::GetInputTextState(id);
    float scrollX=state && (ui::IsItemActive() || state->HasSelection())?state->Scroll.x:0;
    auto* d=child->DrawList;
    V pad=ui::GetStyle().FramePadding;
    float x0=child->Pos.x+pad.x-scrollX;
    float y=child->Pos.y+pad.y-child->Scroll.y;
    auto rect=child->InnerClipRect;
    d->PushClipRect(rect.Min,rect.Max,false);
    parent->DrawList->PushClipRect(top,V(top.x+48,top.y+height),true);
    int line=1;
    bool block=false;
    const char* p=buf;
    while(y<rect.Max.y) {
        const char* end=strchr(p,'\n');
        if(!end) end=p+strlen(p);
        bool show=y+lineHeight>=rect.Min.y;
        if(show) {
            char num[16];snprintf(num,sizeof num,"%4d",line);
            bool error=gpuError.find(cellName(index)+"("+std::to_string(line)+",")!=std::string::npos;
            parent->DrawList->AddText(V(top.x+2,y),error?IM_COL32(255,118,101,255):IM_COL32(102,131,154,255),num);
            if(error) d->AddRectFilled(V(rect.Min.x,y),V(rect.Max.x,y+lineHeight),IM_COL32(209,56,40,65));
        }
        float x=x0;
        while(p<end) {
            const char* a=p;
            ImU32 color=IM_COL32(158,174,197,255);
            unsigned char ch=(unsigned char)*p;
            if(block || (*p=='/' && p[1]=='*')) {
                if(!block) p+=2;
                block=true;
                while(p<end && !(p[0]=='*' && p[1]=='/')) ++p;
                if(p<end) { p+=2;block=false; }
                color=IM_COL32(119,163,131,255);
            } else if(*p=='/' && p[1]=='/') {
                p=end;color=IM_COL32(119,163,131,255);
            } else if(*p=='#') {
                p=end;color=IM_COL32(230,144,191,255);
            } else if(isalpha(ch) || ch=='_') {
                while(p<end && (isalnum((unsigned char)*p) || *p=='_')) ++p;
                color=tokenColor(std::string_view(a,p-a),*p);
            } else if(isdigit(ch) || (ch=='.' && isdigit((unsigned char)p[1]))) {
                while(p<end && (isdigit((unsigned char)*p) || *p=='.')) ++p;
                if(p<end && (*p=='e'||*p=='E')) {
                    ++p;if(p<end && (*p=='+'||*p=='-')) ++p;
                    while(p<end && isdigit((unsigned char)*p)) ++p;
                }
                color=IM_COL32(247,157,117,255);
            } else {
                ++p;
                while(p<end && (*p & 0xC0)==0x80) ++p;
            }
            if(show) {
                if(x<rect.Max.x) d->AddText(V(x,y),color,a,p);
                x+=ui::GetFont()->CalcTextSizeA(lineHeight,FLT_MAX,0,a,p).x;
            }
        }
        if(!*end) break;
        p=end+1; y+=lineHeight; ++line;
    }
    parent->DrawList->PopClipRect();
    d->PopClipRect();
    if(mono) ui::PopFont();
    return changed;
}

// Snippets are read-only. Copying one must never modify the live document.
static const char* shaderExample(int kind) {
    switch(kind) {
    case Surface: return R"(// UV runs from 0 to 1. Raise mesh resolution for finer waves.
float2 plane = (uv - 0.5) * 6.0;
float wave = sin(plane.x * 4.0 - time * 2.0);
return float3(plane.x, 0.3 * wave, plane.y);)";
    case Generate: return R"(// Try 32 instances. Each ID occupies one point on a ring.
float angle = 2.0 * PI * id / max(1.0, float(count));
item.pos = float3(cos(angle), 0, sin(angle)) * 2.0;
item.size = 0.12;
item.color = float3(1.0, 0.32, 0.05);)";
    case Modify: return R"(// Transform receives an existing item. Preserve its other fields.
item.pos.xz = turn(item.pos.xz, time * 0.5);
item.pos.y += 0.25 * sin(time * 3.0 + id * 0.2);)";
    case Material: return R"(// n is the surface normal. v points toward the camera.
float rim = pow(1.0 - saturate(dot(n, v)), 3.0);
return color * 0.6 + float3(0.1, 0.5, 1.0) * rim;)";
    case Backdrop: return R"(// uv.y increases downward. Keep the horizon brighter.
float horizon = 1.0 - abs(uv.y * 2.0 - 1.0);
return lerp(float3(0.01, 0.02, 0.06), float3(0.3, 0.55, 1), horizon);)";
    case Texture: case Canvas: return R"(// Generate a tileable mask. Sample image or tex_name in a Material.
float2 tile = frac(uv * 8.0) - 0.5;
float ink = 1.0 - smoothstep(0.28, 0.30, length(tile));
return lerp(float3(0.02, 0.03, 0.06), float3(1, 0.45, 0.1), ink);)";
    case Filter: return R"(// Offset one channel while preserving the other two.
float2 offset = float2(0.002, 0);
float red = inputFrame.SampleLevel(linearClamp, uv + offset, 0).r;
return float3(red, color.gb);)";
    case Ribbon: return R"(// u runs along the strip. Anchor the spiral at the instance position.
float angle = 6.0 * PI * u + time;
width = 2.0;
light = item.color * (1.0 - u);
return item.pos + float3(cos(angle), u * 3.0, sin(angle));)";
    case SharedCode: return R"(// Call warmPulse(time) from another operator.
float3 warmPulse(float seconds) {
    return float3(1, 0.22, 0.03) * (0.5 + 0.5 * sin(seconds));
})";
    case Dispatch: return R"(// Write every field. Read back through Store or draw this stream.
Item pointItem = (Item)0;
pointItem.pos = sphere(float2(hash(id), hash(id + 123)));
pointItem.size = 0.02;
pointItem.color = float3(0.1, 0.7, 1);
result[id] = pointItem;)";
    case Feedback: case Particles: return R"(// reset is true after a time jump. dt is the elapsed time in seconds.
if (reset || item.pos.y > 1.5) {
    item.pos = float3(hash(id) * 4.0 - 2.0, -1.5, 0);
    item.color = float3(0.2, 0.7, 1.0);
    item.size = 0.035;
}
item.pos.y += dt * (0.5 + hash(id + 3));)";
    case Pbd: return R"(// Integration fragment inside solveCS for a particle solver.
// Use the same identifiers as your own loop. Keep group barriers uniform.
float dt = 1.0 / 90.0;
velocity.y -= 9.81 * pbdParams.x * dt;
position += velocity * dt;
// Write the updated Body to trajectory[stepIndex * BALLS + id].)";
    case Volume: return R"(// Start with a depth fog before adding shadow samples.
float depth = inputFrame.SampleLevel(linearClamp, uv, 0).a;
float transmission = exp(-0.04 * min(depth, 30.0));
return lerp(float3(0.4, 0.5, 0.7), color, transmission);)";
    default: return "";
    }
}

static void opticalEditor(int i,int kind,int role) {
    auto& src=project.source[i];
    auto original=passDefault(kind,role);
    const auto& text=src.empty()?original:src;
    ui::TextWrapped("%s / %s",gpuNames[kind],roles[role].tip);
    ui::TextDisabled("scene = HDR input    glow = second input    postParams.xy = texel size");
    if(ui::CollapsingHeader("Bindings and helpers")) {
        ui::BeginChild("##bindings",V(0,125),true);
        auto bindings=section("cbuffer Frame","static const float3 goldLight");
        ui::TextUnformatted(bindings.c_str());
        if(role==3 || role==0) ui::TextUnformatted(section("float3 tent(","float4 reducePS").c_str());
        ui::EndChild();
    }
    char buf[16384];
    if(text.size()>=sizeof buf) {ui::TextDisabled("Pass exceeds the source limit.");return;}
    strcpy_s(buf,text.c_str());
    ui::PushID(i);
    if(codeInput(i,buf,sizeof buf,std::max(100.f,ui::GetContentRegionAvail().y-98))) {
        src=buf;dirty=true;status="HLSL pending";
    }
    if(ui::Button("Apply   Ctrl+Enter") || (ui::GetIO().KeyCtrl && ui::IsKeyPressed(ImGuiKey_Enter,false))) needsApply=true;
    ui::SameLine();
    if(ui::Button("Restore built-in")) {src.clear();editGpu();}
    ui::SameLine();
    ui::TextDisabled("%s",src.empty() || src==original?"Built-in":"Project override");
    if(!gpuError.empty()) ui::TextWrapped("%s",gpuError.c_str());
    else if(!strcmp(status,"HLSL pending")) ui::TextDisabled("Pending changes. Press Ctrl+Enter.");
    ui::PopID();
}
static void shaderPanel() {
    if(!shaderOpen) return;
    ui::SetNextWindowSize(V(840,550),ImGuiCond_FirstUseEver);
    if(ui::Begin("Shader source",&shaderOpen)) {
        int i=gpuSelection,k=project.gpu[i].kind;
        ui::TextColored(rgb(amber),"%s   /   %s",cellName(i).c_str(),gpuNames[k]);
        if(!project.stage[i].empty()) {ui::SameLine();ui::TextUnformatted(project.stage[i].c_str());}
        ui::TextWrapped("%s %s",notes[k].what,notes[k].needs);
        int role=0,ownerKind=passOwner(i,role);
        if(ownerKind) opticalEditor(i,ownerKind,role);
        else if(*defaults[k]) {
            auto& src=project.source[i];
            auto hint=src.find("// @help ");
            if(hint!=std::string::npos) {
                hint+=9;
                ui::TextWrapped("%s",src.substr(hint,src.find('\n',hint)-hint).c_str());
            }
            if(ui::CollapsingHeader("Example and shader inputs")) {
                ui::TextWrapped("%s",notes[k].example);
                bool grid=k==Pbd && src.find("// @grid")!=std::string::npos;
                const char* snippet=grid?R"(// Grid loop fragment. Diffuse velocity between four neighbours.
// Insert after the field is synchronized and before the pressure solve.
float2 meanFlow = (field[west].xy + field[east].xy +
                   field[north].xy + field[south].xy) * 0.25;
value.xy = lerp(value.xy, meanFlow, 0.05);)":shaderExample(k);
                if(grid && src.find("// @grid 3D")!=std::string::npos)
                    snippet=R"(// Volume loop fragment. Replace the existing jet declaration.
// A wider nozzle heats a larger section of the grid.
float jet = exp(-dot(local, local) * 0.70);)";
                if(k==Modify && eventParent(project,i)>=0)
                    snippet=R"(// Inside a called Transform, source is the previous pass.
// Diffuse one scalar along a line. Each thread writes only its own item.
uint left = id > 0 ? id - 1 : 0;
uint right = min(id + 1, count - 1);
float mean = (source[left].size + source[right].size) * 0.5;
item.size = lerp(item.size, mean, 0.4);
if (loopIndex + 1 == loopCount) item.color = item.size.xxx;)";
                if(*snippet) {
                    if(ui::SmallButton("Copy example")) ui::SetClipboardText(snippet);
                    ui::SameLine();ui::TextDisabled(k==Pbd?"Loop fragment":"Example only. Your shader stays unchanged.");
                    ui::BeginChild("##sample",V(0,122),0,ImGuiWindowFlags_HorizontalScrollbar);
                    if(mono) ui::PushFont(mono,15);
                    ui::TextUnformatted(snippet);
                    if(mono) ui::PopFont();
                    ui::EndChild();
                }
                ui::TextWrapped("time is in seconds. controls.xyzw comes from Params outputs 7 to 10. effects.xyzw controls light, bloom, flares and aperture.");
                if(k!=SharedCode) ui::TextWrapped("%s maps to the four Inspector values, in order.",k==Pbd?"pbdParams.xyzw":"k.xyzw");
                ui::TextWrapped("turn(p, angle) rotates a float2 in radians. hash(x) returns a repeatable value in [0,1). saturate(x) clamps to [0,1].");
                if(hasPbd(project.gpu)) ui::TextWrapped("Simulation stores states[step * BALLS + id] at 90 Hz. Check the Simulation node for the meaning of each channel and its sampling helpers.");
            }
            char buf[16384];
            strcpy_s(buf,project.source[i].c_str());
            ui::PushID(i);
            if(codeInput(i,buf,sizeof buf,std::max(100.f,ui::GetContentRegionAvail().y-112))) {
                project.source[i]=buf;dirty=true;status="HLSL pending";
            }
            ui::PopID();
            if(ui::Button("Apply   Ctrl+Enter") || (ui::GetIO().KeyCtrl && ui::IsKeyPressed(ImGuiKey_Enter,false))) needsApply=true;
            ui::SameLine();
            if(ui::Button("Reset shader")) {project.source[i]=shaderDefault(k);editGpu();}
            ui::SameLine();
            ui::TextDisabled("%zu / 16383 bytes",project.source[i].size());
            if(!gpuError.empty()) {
                ui::PushStyleColor(ImGuiCol_Text,IM_COL32(255,150,128,255));
                ui::TextWrapped("%s",gpuError.c_str());ui::PopStyleColor();
            } else ui::TextDisabled("%s",!strcmp(status,"HLSL pending")?"Pending changes. Press Ctrl+Enter.":"Shader active");
        } else {
            ui::TextWrapped("%s",notes[k].example);
            ui::TextDisabled("This operator has no editable shader.");
        }
    }
    ui::End();
}
