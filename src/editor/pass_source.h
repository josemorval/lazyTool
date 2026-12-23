#pragma once
// Roles match the pixel shader table in gpu_runtime.h. The level loops own
// texture allocation, while the user owns the HLSL run at each level.
struct PassRole {const char *name,*begin,*end,*tip;};
inline constexpr PassRole roles[]={
    {"Composite","float4 finishPS(","// End composite","Preserve center.a. It carries the depth for downstream passes."},
    {"Extract","float4 bloomPS(","float3 tent(","Average four HDR samples after applying the soft threshold."},
    {"Reduce","float3 tent(","float4 expandPS(","One invocation per smaller level. The 3x3 tent weights sum to 16."},
    {"Expand","float4 expandPS(","Texture2D optics","Blend the local level with the softer image from the smaller level."},
    {"Lens","float3 ghost(","Texture2D original","Integrate ghosts, streaks and six-ray diffraction at quarter resolution."},
    {"Focus","float iris(","// Approximate one diffuse","Near and far layers use signed blur radii. Keep depth in alpha."},
    {"Bounce","float3 viewPoint(","float4 combineBouncePS(","Gather indirect light at half resolution."},
    {"Indirect mix","float4 combineBouncePS(","float4 bloomPS(","Upsample indirect lighting while respecting depth."}
};
inline bool opticalEvent(int k) {return k==FxBloom || k==FxLens || k==BounceGI;}
inline std::vector<int> passRoles(int k) {
    if(k==FxBloom) return {1,2,3,0};
    if(k==FxLens) return {1,2,4,0};
    if(k==BounceGI) return {6,7};
    if(k==FxFocus) return {5};
    if(k==FxTone || k==FxFinish || k==FxFilm || k==FxFringe || k==FxOutput) return {0};
    return {};
}
inline const std::string& passLibrary() {
    static const std::string text=[] {
        std::ifstream in("src/scene.hlsl");
        return std::string(std::istreambuf_iterator<char>(in),{});
    }();
    return text;
}
inline std::string section(const char* from,const char* to) {
    auto& lib=passLibrary();
    auto i=lib.find(from),j=lib.find(to,i);
    return i==lib.npos || j==lib.npos?"":lib.substr(i,j-i);
}
inline std::string passDefault(int kind,int role) {
    auto& r=roles[role];
    std::string text=std::string("// ")+r.tip+"\n";
    if(role) return text+section(r.begin,r.end);
    if(kind==FxTone) text+=section("float3 tone(","// Keep these IDs");
    text+=section("float4 finishPS(","    // Radial separation");
    if(kind==FxFringe) text+=section("    // Radial separation","    int diagnostic=");
    text+="    int diagnostic=(int)grading.w;\n";
    if(kind==FxFringe) text+=section("    if(stage==PostFringe","    if(stage==PostFinish");
    if(kind==FxFinish) text+=section("    if(stage==PostFinish","    if(stage==PostBloom");
    if(kind==FxBloom) text+=section("    if(stage==PostBloom","    if(stage==PostLens");
    if(kind==FxLens) text+=section("    if(stage==PostLens","    if(stage==PostTone");
    if(kind==FxTone) text+=section("    if(stage==PostTone","    if(stage==PostFilm");
    if(kind==FxFilm) text+=section("    if(stage==PostFilm","    if(stage!=PostDisplay");
    if(kind==FxOutput) return text+section("    if(diagnostic==4)","// End composite");
    return text+"    return float4(color,center.a);\n}\n";
}
// Append independent shader translation units after the graph. The same
// byte stream is compressed into the standalone player.
inline void appendPass(std::string& code,int slot,int kind,int role,const std::string& body) {
    if(body.empty() || body==passDefault(kind,role)) return;
    auto& r=roles[role];
    auto& lib=passLibrary();
    std::string unit=lib.substr(0,lib.find(r.begin));
    if(role==0 && kind==FxTone)
        unit.erase(unit.find("float3 tone("),section("float3 tone(","// Keep these IDs").size());
    unit+="\n#line 1 \""+cellName(slot)+" "+r.name+"\"\n"+body+"\n";
    code.push_back(0);
    code.push_back(char(slot));
    code.push_back(char(role));
    code+=unit;
}
