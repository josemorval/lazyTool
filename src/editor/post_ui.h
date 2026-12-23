#pragma once

static constexpr const char* fxNames[]={"Depth of field","Bloom","Lens optics","Tone mapping","Film & color","Finishing","Shutter & iris","Chromatic fringe"};
static constexpr const char* fxLabels[]={
    "Aperture scale","Max blur (px)","Bokeh aspect","Highlight gain",
    "Intensity","Threshold","Soft knee","Scatter",
    "Streaks","Ghosts","Flare gain","Chromatic fringe",
    "Curve","Contrast","Middle gray","Shoulder",
    "Saturation","Temperature","Vignette","Grain",
    "Sharpen","Contact AO","Black lift","Frame height",
    "Shutter (ms)","Temporal samples","Hexagonal bokeh","Six-ray flare","Falloff","Center X","Center Y","Dispersion"};
static constexpr float fxBase[FX_COUNT]=FX_DEFAULTS;
static void postInspector(GpuOp& op) {
    int fxGroup=op.kind-FxFocus;
    bool changed=false;
    float values[FX_COUNT]=FX_DEFAULTS;
    std::copy_n(op.arg,4,values+fxGroup*4);
    if(fxGroup==7) values[11]=op.aim[0];
    ui::TextColored(rgb(amber),"%s",fxNames[fxGroup]);
    ui::Separator();
    for(int index=fxGroup*4-(fxGroup==7);index<fxGroup*4+4;index++) {
        int j=(fxGroup==7 && index==27)?11:index;
        if(j==11 && fxGroup==2) continue;
        ui::PushID(j);
        ui::TextUnformatted(j==11 && fxGroup==7?"Amount":fxLabels[j]);
        if(j==25) {
            int samples=int(values[j]+.5f);
            if(ui::SliderInt("##samples",&samples,1,8,"%d",ImGuiSliderFlags_AlwaysClamp)) {
                values[j]=float(samples);if(samples==1) values[24]=0;changed=true;
            }
        } else if(j==12) {
            int m=int(values[j]+.5f);
            if(ui::Combo("##tone",&m,"Filmic luma\0ACES fit\0Exponential\0")) { values[j]=float(m);changed=true; }
        } else if(ui::SliderFloat("##f",&values[j],fxLo[j],fxHi[j],"%.3f",ImGuiSliderFlags_AlwaysClamp)) {
            if(j==24 && values[j]>0 && values[25]<1.5f) values[25]=3;
            changed=true;
        }
        ui::PopID();
    }
    if(fxGroup==0) {
        ui::TextUnformatted("DOF quality");
        changed|=ui::Combo("##dofQuality",&op.count,"Preview\0High\0Ultra\0");
        ui::SetItemTooltip("Preview: 36 taps. High: filtered blocks. Ultra: every pixel inside the iris.");
    }
    if(fxGroup!=6 && ui::TreeNode("Animate from Params")) {
        const char* fields[]={"Off",fxLabels[fxGroup*4],fxLabels[fxGroup*4+1],
                              fxLabels[fxGroup*4+2],fxLabels[fxGroup*4+3],"Amount"};
        int field=int(op.aim[1]),signal=int(op.aim[2]);
        if(ui::Combo("Field",&field,fields,fxGroup==7?6:fxGroup==2?4:5)) {
            op.aim[1]=float(field);
            if(!op.aim[3]) op.aim[3]=1;
            changed=true;
        }
        if(field) {
            if(ui::Combo("Signal",&signal,targets,11)) {op.aim[2]=float(signal);changed=true;}
            changed|=ui::SliderFloat("Gain",&op.aim[3],-4,4);
            ui::TextWrapped("Multiplies the selected value by the animated signal and gain.");
        }
        ui::TreePop();
    }
    if(ui::Button("Reset node")) {
        op.aim[1]=op.aim[2]=op.aim[3]=0;
        if(fxGroup==0) op.count=1;
        if(fxGroup==7) values[11]=fxBase[11];
        std::copy_n(fxBase+fxGroup*4,4,values+fxGroup*4);
        changed=true;
    }
    if(changed) {
        std::copy_n(values+fxGroup*4,4,op.arg);
        if(fxGroup==7) op.aim[0]=values[11];
        needsApply=dirty=true;
    }
    const char* help[]={
        "Focus map shows near in red, sharp in green and far in blue. Camera focus and Aperture also follow Parameters.",
        "Bright pass shows the light above threshold. Scatter shifts energy towards broader halos.",
        "Flare gain scales streaks and ghosts. The Lens flare track scales all three effects. Streaks and ghosts use visible HDR highlights. Open Chromatic fringe for detailed controls.",
        "Exposure is animated in Parameters. Filmic luma preserves hue and desaturates near white.",
        "Set saturation to zero for neutral monochrome. Grain is applied after the display curve.",
        "Frame height is half the visible vertical extent. Set 0.5 for full frame.",
        "Try 20 ms with 4 samples on moving geometry. Each sample renders the scene again. One sample disables shutter. Use solid view. Hexagon shapes out-of-focus lights. Six-ray only shows stars before the Lens flare track. If empty, lower Bloom threshold and check Bright pass.",
        "Try Amount 1.5 on bright edges. Higher Falloff confines color to the edges. Center X/Y move the optical axis from the top left (0,0). Dispersion blends overlapping color bands. Fringe only shows the amplified difference."};
    ui::TextWrapped("%s",help[fxGroup]);
}
