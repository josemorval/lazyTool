#pragma once
// Console palette. Reserve inverse orange for the current tool and transport.
static constexpr ImU32 ink=IM_COL32(19,15,13,255), paper=IM_COL32(255,239,219,255),
    accent=IM_COL32(255,132,42,255), amber=IM_COL32(255,192,103,255),
    cyan=IM_COL32(255,178,109,255), green=IM_COL32(225,202,138,255),
    pink=IM_COL32(255,151,121,255), lemon=IM_COL32(255,217,129,255),
    red=IM_COL32(255,99,82,255), blue=IM_COL32(234,167,134,255),
    graphite=IM_COL32(50,39,33,255), dim=IM_COL32(196,172,151,255);
static ImVec4 rgb(ImU32 c) { return ui::ColorConvertU32ToFloat4(c); }
static void consoleStyle() {
    ui::StyleColorsDark();
    auto& s=ui::GetStyle();
    s.WindowPadding=V(10,9);s.FramePadding=V(7,4);s.ItemSpacing=V(7,5);
    s.ScrollbarSize=11;s.GrabMinSize=9;
    s.TabRounding=s.FrameRounding=s.ScrollbarRounding=s.GrabRounding=s.WindowRounding=0;
    s.FrameRounding=3;s.GrabRounding=3;s.ScrollbarRounding=5;
    s.DockingSeparatorSize=3;
    auto c=s.Colors;
    const auto panel=rgb(IM_COL32(30,24,21,255)),hot=rgb(IM_COL32(96,53,28,255));
    c[ImGuiCol_Text]=rgb(paper);c[ImGuiCol_TextDisabled]=rgb(dim);
    c[ImGuiCol_WindowBg]=c[ImGuiCol_PopupBg]=panel;
    c[ImGuiCol_MenuBarBg]=c[ImGuiCol_TitleBg]=c[ImGuiCol_ScrollbarBg]=rgb(ink);
    c[ImGuiCol_TitleBgActive]=c[ImGuiCol_TitleBgCollapsed]=rgb(graphite);
    c[ImGuiCol_Border]=c[ImGuiCol_Separator]=rgb(IM_COL32(78,56,42,255));
    c[ImGuiCol_Button]=c[ImGuiCol_FrameBg]=c[ImGuiCol_Tab]=c[ImGuiCol_TabDimmed]=rgb(graphite);
    c[ImGuiCol_TabDimmedSelected]=c[ImGuiCol_TabSelected]=rgb(IM_COL32(85,48,26,255));
    c[ImGuiCol_TabDimmedSelectedOverline]=rgb(IM_COL32(116,84,54,255));
    c[ImGuiCol_Header]=c[ImGuiCol_HeaderHovered]=c[ImGuiCol_ButtonHovered]=
        c[ImGuiCol_FrameBgHovered]=c[ImGuiCol_TabHovered]=hot;
    c[ImGuiCol_FrameBgActive]=c[ImGuiCol_HeaderActive]=c[ImGuiCol_ButtonActive]=rgb(IM_COL32(143,66,21,255));
    c[ImGuiCol_ScrollbarGrab]=rgb(IM_COL32(114,77,52,255));
    c[ImGuiCol_TabSelectedOverline]=c[ImGuiCol_CheckMark]=c[ImGuiCol_SliderGrab]=
        c[ImGuiCol_SeparatorActive]=c[ImGuiCol_SeparatorHovered]=c[ImGuiCol_ScrollbarGrabActive]=
        c[ImGuiCol_NavCursor]=c[ImGuiCol_ResizeGripActive]=rgb(accent);
    c[ImGuiCol_SliderGrabActive]=c[ImGuiCol_ScrollbarGrabHovered]=c[ImGuiCol_ResizeGripHovered]=rgb(amber);
    c[ImGuiCol_ResizeGrip]=c[ImGuiCol_DockingPreview]=c[ImGuiCol_TextSelectedBg]=ImVec4(1,.48f,.08f,.36f);
}
static bool keyButton(const char* label,bool on,V size=V(0,0)) {
    if(on) {
        ui::PushStyleColor(ImGuiCol_Button,accent);ui::PushStyleColor(ImGuiCol_Text,ink);
        ui::PushStyleColor(ImGuiCol_ButtonHovered,amber);ui::PushStyleColor(ImGuiCol_ButtonActive,lemon);
    }
    bool pressed=ui::Button(label,size);
    if(on) ui::PopStyleColor(4);
    return pressed;
}
