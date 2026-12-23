#pragma once
static int dragLeft,dragRight,barHeight;
static void titleControls() {
    float width=ui::GetWindowWidth();
    barHeight=int(ui::GetFrameHeight());
    dragRight=int(width)-132;
    if(ui::GetCursorPosX()+150<dragRight) {
        ui::SetCursorPosX(float(dragRight-150));
        ui::TextColored(rgb(amber),"DX11  %5.1f FPS",ui::GetIO().Framerate);
    }
    bool maximized=IsZoomed(owner)!=0;
    for(int k=0;k<3;k++) {
        ui::SetCursorPosX(float(dragRight+44*k));
        ui::PushID(800+k);
        if(ui::InvisibleButton("caption",V(44,float(barHeight)))) {
            if(k==2) PostMessage(owner,WM_CLOSE,0,0);
            else PostMessage(owner,WM_SYSCOMMAND,k==0?SC_MINIMIZE:maximized?SC_RESTORE:SC_MAXIMIZE,0);
        }
        auto d=ui::GetWindowDrawList();
        V a=ui::GetItemRectMin();
        if(ui::IsItemHovered()) d->AddRectFilled(a,ui::GetItemRectMax(),k==2?IM_COL32(178,58,27,255):graphite);
        float x=a.x+22,y=a.y+int(barHeight/2);
        if(!k) d->AddLine(V(x-5,y+3),V(x+5,y+3),paper);
        else if(k==1) {
            if(maximized) {
                d->AddRect(V(x-2,y-6),V(x+5,y+1),paper);
                d->AddRectFilled(V(x-5,y-3),V(x+2,y+4),ink);
            }
            d->AddRect(V(x-5,y-3),V(x+(maximized?2:4),y+4),paper);
        } else {
            d->AddLine(V(x-4,y-4),V(x+4,y+4),paper,1.4f);
            d->AddLine(V(x+4,y-4),V(x-4,y+4),paper,1.4f);
        }
        ui::PopID();
    }
}
static LRESULT frameHit(HWND hwnd,LPARAM l) {
    POINT pt={(short)LOWORD(l),(short)HIWORD(l)};
    ScreenToClient(hwnd,&pt);
    RECT r;GetClientRect(hwnd,&r);
    if(!IsZoomed(hwnd)) {
        bool left=pt.x<6,right=pt.x>=r.right-6;
        if(pt.y<5) return left?HTTOPLEFT:right?HTTOPRIGHT:HTTOP;
        if(pt.y>=r.bottom-6) return left?HTBOTTOMLEFT:right?HTBOTTOMRIGHT:HTBOTTOM;
        if(left || right) return left?HTLEFT:HTRIGHT;
    }
    if(pt.y<barHeight && (pt.x<133 || (pt.x>=dragLeft && pt.x<dragRight))
        && !ui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopup)) return HTCAPTION;
    return HTCLIENT;
}
