// Interactive exports only. Average the interval between successful presents,
// including sync and the overlay, even when the animation clock is paused.
static const int viewPass[]={0,1,4,2,0};
static const char *viewName[]={"FINAL","SCENE","DEPTH","BLOOM","WIRE"};
static int viewIndex,showHelp,showStats;
static unsigned fps10,ms10,frames,firstTick;
static void countFrame(unsigned frequency)
{
    LARGE_INTEGER tick;
    unsigned span;
    QueryPerformanceCounter(&tick);
    span=tick.LowPart-firstTick;
    if(!firstTick || span>frequency*2u) {
        firstTick=tick.LowPart;
        frames=0;
        return;
    }
    frames++;
    if(span>=frequency/2) {
        fps10=(int)(10.f*frames*frequency/span+.5f);
        ms10=(int)(10000.f*span/frequency/frames+.5f);
        firstTick=tick.LowPart;
        frames=0;
    }
}

// Upload only a small rectangle. No font files or UI runtime in the demo.
static void drawHud(float seconds)
{
    enum { W=420, H=102 };
    static HDC dc;
    static BITMAPINFO info;
    static void *pixels;
    static char line[128];
    static RECT area={0,0,W,H};
    static D3D11_BOX box={12,12,0,12+W,12+H,1};
    ID3D11Resource *back;
    unsigned clockMs=(int)(seconds*1000);
    if(!showStats && !showHelp) return;
    if(!dc) {
        HBITMAP image;
        info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth=W;
        info.bmiHeader.biHeight=-H;
        info.bmiHeader.biPlanes=1;
        info.bmiHeader.biBitCount=32;
        dc=CreateCompatibleDC(0);
        image=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,0,0);
        if(!image || !dc) return;
        SelectObject(dc,image);
        SelectObject(dc,GetStockObject(ANSI_FIXED_FONT));
        SetBkMode(dc,TRANSPARENT);
    }
    if(!pixels) return;
    FillRect(dc,&area,(HBRUSH)GetStockObject(BLACK_BRUSH));
    SetTextColor(dc,RGB(246,246,246));
    wsprintfA(line,"%s  %u.%03u s  %u.%u FPS  %u.%u ms  %s",viewName[viewIndex],
        clockMs/1000,clockMs%1000,fps10/10,fps10%10,ms10/10,ms10%10,paused?"PAUSE":"PLAY");
    TextOutA(dc,10,6,line,lstrlenA(line));
    if(showHelp) {
        static const char *keys[]={"1 Final     2 Scene     3 Depth",
            "4 Bloom     5 Wireframe overlay","Space Pause / resume     R Restart     Esc Exit",
            "F Stats     H / F1 Help"};
        int j;
        for(j=0;j<4;j++) TextOutA(dc,10,27+j*18,keys[j],lstrlenA(keys[j]));
    }
    GdiFlush();
    box.bottom=box.top+(showHelp?H:27);
    ID3D11DeviceContext_OMSetRenderTargets(ctx,0,0,0);
    ID3D11RenderTargetView_GetResource(output.rt,&back);
    ID3D11DeviceContext_UpdateSubresource(ctx,back,0,&box,pixels,W*4,0);
    ID3D11Resource_Release(back);
}
