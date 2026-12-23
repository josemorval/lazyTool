#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include "collapse.h"

enum { W=1320,H=830, CHUNK=1024, BUFFERS=5 };
static HWND window;
static Project song,saved,history[96];
static int cursor,last,sel=LEAD,col=2,solo=-1,loop,playing,position,head,dirty;
static char path[MAX_PATH],status[180]="Selecciona un bloque para escuchar y cambiar su patrón.";
static int mouseX,mouseY,drag=-1,source=-1,downX,downY,hover=-1;
static int clientW=W,clientH=H;
static LoomPlayer player;
static HWAVEOUT device;
static WAVEHDR headers[BUFFERS];
static short audio[BUFFERS][CHUNK*2];
static int nextBuffer,queued;
static const char *names[]={"Acordes","Bajo","Melodía","Bombo","Caja + hats","Aire"};
static const char *labels[ROWS][6]={
    {"i","VI","III","VII","iv","v"},
    {"Silencio","Sostenido","Pulso","A contratiempo","Salto","Octavas"},
    {"Silencio","Larga","Respuesta","Ascenso","Descenso","Arpegio"},
    {"Silencio","Medio","Recto","Roto","Síncopa","Doble"},
    {"Silencio","Eco","Abierto","Atrás","Trama","Rápido"},
    {"Silencio","Brisa","Viento","Ráfagas","Niebla","Temporal"}
};
static const char *keys[]={"Do","Do#","Re","Mib","Mi","Fa","Fa#","Sol","Lab","La","Sib","Si"};
static const char *styles[]={"Umbral","Órbita","Bruma"};
static const char *sections[]={"Entrada","Pulso","Tema","Subida","Pausa","Retorno","Cima","Salida"};
static void say(const char *s) { snprintf(status,sizeof status,"%s",s); }
static int length(void) { return loom_length(&song.music); }
static int boundary(int c) { return (int)((double)c*length()/COLS); }
static void seek(int frame) {
    position=frame<0?0:frame>=length()?0:frame;
    head=position;
    if(device) waveOutReset(device);
    nextBuffer=queued=0;
    loom_init(&player,position);
}
static short pcm(float x) { return (short)(x*30800); }
static void pump(void) {
    int b;
    LoomSong live=song.music;
    if(!playing || !device) return;
    if(solo>=0) for(b=0;b<ROWS;b++) live.mute[b]=(b!=solo);
    for(b=0;b<BUFFERS;b++) {
        int i,n=nextBuffer;
        WAVEHDR *h=&headers[n];
        if(h->dwFlags&WHDR_INQUEUE) break;
        if(queued==BUFFERS) {
            --queued;
            position=(int)h->dwUser;
            if(position>=length() && !loop) { playing=0; seek(0); return; }
        }
        for(i=0;i<CHUNK;i++) {
            float out[2]={0};
            if(loop && (head>=boundary(col+1) || head<boundary(col))) {
                head=boundary(col);
                player.frame=head;
                player.step=-1;
            }
            if(head<length()) {
                loom_frame(&player,&live,out);
                head++;
            }
            audio[n][2*i]=pcm(out[0]);
            audio[n][2*i+1]=pcm(out[1]);
        }
        h->dwUser=head;
        if(waveOutWrite(device,h,sizeof(*h))) {
            playing=0; say("No se pudo enviar audio al dispositivo."); return;
        }
        queued++;
        nextBuffer=(n+1)%BUFFERS;
    }
}
static void play(void) {
    if(!device) { say("Sin salida de audio. Puedes exportar WAV."); return; }
    playing=!playing;
    if(!playing) seek(position);
    else { if(loop) seek(boundary(col)); pump(); }
}
static void syncSong(void) {
    int old=loom_length(&history[cursor].music);
    if(old!=length()) seek((int)((double)position*length()/old));
    else if(!playing) player.step=-1;
    dirty=memcmp(&song,&saved,sizeof song)!=0;
}
static void commit(void) {
    if(!memcmp(&history[cursor],&song,sizeof song)) return;
    syncSong();
    if(cursor==95) { memmove(history,history+1,95*sizeof song); --cursor; }
    history[++cursor]=song; last=cursor;
}
static void undo(int direction) {
    int k=cursor+direction;
    if(k<0 || k>last) return;
    song=history[k]; syncSong(); cursor=k;
    say(direction<0?"Cambio deshecho.":"Cambio restaurado.");
}
static int valid(const Project *p) {
    const LoomSong *m=&p->music;
    int r,c;
    if(m->bpm<60 || m->bpm>160 || m->bars<1 || m->bars>8 ||
       m->key<0 || m->key>11 || p->style<0 || p->style>2 || !p->seed) return 0;
    if((unsigned)m->veil>100 || (unsigned)m->space>100 || (unsigned)m->warmth>100 ||
       (unsigned)p->density>100 || (unsigned)p->variation>100) return 0;
    for(r=0;r<ROWS;r++) {
        if(m->volume[r]>100 || m->mute[r]>1) return 0;
        for(c=0;c<COLS;c++)
            if(m->tile[r][c]>=TILES || p->lock[r][c]>1 || p->energy[c]>100) return 0;
    }
    return 1;
}
static int writeFile(const char *dest,int type) {
    FILE *f=fopen(dest,"wb");
    int i,j;
    if(!f) return 0;
    if(type==0) {
        fwrite("LOOM01",1,6,f);
        fwrite(&song,sizeof song,1,f);
    } else if(type==1) {
        static LoomPlayer offline;
        unsigned size=length()*4;
        unsigned header[]={0x46464952,36+size,0x45564157,0x20746d66,16,0x00020001,
                           LOOM_RATE,LOOM_RATE*4,0x00100004,0x61746164,size};
        fwrite(header,sizeof header,1,f);
        loom_init(&offline,0);
        for(i=0;i<length();i++) {
            float out[2];
            short pair[2];
            loom_frame(&offline,&song.music,out);
            pair[0]=pcm(out[0]); pair[1]=pcm(out[1]);
            fwrite(pair,4,1,f);
        }
    } else {
        const LoomSong *s=&song.music;
        // The exported header contains the score and player, never the editor or solver.
        HRSRC res=FindResourceA(NULL,MAKEINTRESOURCEA(101),RT_RCDATA);
        if(!res) { fclose(f); return 0; }
        fwrite(LockResource(LoadResource(NULL,res)),1,SizeofResource(NULL,res),f);
        fprintf(f,"\nstatic const LoomSong composition = {%d,%d,%d,%d,%d,%d,{\n",s->bpm,s->bars,s->key,s->veil,s->space,s->warmth);
        for(i=0;i<ROWS;i++) {
            fputs("    {",f);
            for(j=0;j<COLS;j++) fprintf(f,"%d,",s->tile[i][j]);
            fputs("},\n",f);
        }
        fputs("},{",f);
        for(i=0;i<ROWS;i++) fprintf(f,"%d,",s->volume[i]);
        fputs("},{",f);
        for(i=0;i<ROWS;i++) fprintf(f,"%d,",s->mute[i]);
        fputs("}};\n",f);
    }
    i=ferror(f);
    return fclose(f)==0 && !i;
}
static int loadFile(const char *file) {
    char sig[6];
    Project p={0};
    FILE *f=fopen(file,"rb");
    int ok;
    if(!f) return 0;
    ok=fread(sig,1,6,f)==6 && !memcmp(sig,"LOOM01",6) &&
       fread(&p,sizeof p,1,f)==1 && valid(&p);
    fclose(f);
    if(!ok) return 0;
    history[0]=saved=song=p; cursor=last=dirty=playing=loop=0; solo=-1;
    strcpy(path,file); seek(0); return 1;
}
static int fileAction(int type);
static int canLeave(void) {
    int a;
    if(!dirty) return 1;
    a=MessageBoxA(window,"¿Guardar los cambios antes de continuar?","Loom",MB_YESNOCANCEL|MB_ICONQUESTION);
    return a==IDNO || (a==IDYES && fileAction(0));
}
static int fileAction(int type) {
    char file[MAX_PATH]="";
    OPENFILENAMEA dlg={sizeof dlg};
    int ok;
    if(type<0 && !canLeave()) return 0;
    dlg.hwndOwner=window; dlg.lpstrFile=file; dlg.nMaxFile=MAX_PATH;
    dlg.lpstrFilter=type==1?"Audio WAV\0*.wav\0":type==2?"Cabecera C\0*.h\0":"Proyecto Loom\0*.loom\0";
    dlg.lpstrDefExt=type==1?"wav":type==2?"h":"loom";
    dlg.Flags=OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(type<0?OFN_FILEMUSTEXIST:OFN_OVERWRITEPROMPT);
    if(type==0 && path[0]) strcpy(file,path);
    if(type>0) strcpy(file,type==1?"Loom.wav":"composition.h");
    if(playing) play();
    if(!(type<0?GetOpenFileNameA(&dlg):GetSaveFileNameA(&dlg))) return 0;
    SetCursor(LoadCursor(NULL,IDC_WAIT));
    ok=type<0?loadFile(file):writeFile(file,type);
    SetCursor(LoadCursor(NULL,IDC_ARROW));
    if(!ok) { say("Error de archivo. Comprueba el formato y la carpeta."); return 0; }
    if(!type) { strcpy(path,file); saved=song; dirty=0; }
    say(type<0?"Proyecto abierto.":type==1?"Mezcla WAV exportada.":type==2?"Partitura y reproductor C exportados.":"Proyecto guardado.");
    return 1;
}

// Immediate-mode Win32 canvas. Coordinates stay in the design grid when scaled.
#define RGBX(v) RGB(((v)>>16)&255,((v)>>8)&255,(v)&255)
#define BG 0x101419
#define PANEL 0x191f26
#define FILL 0x252d36
#define LIGHT 0xedf2ee
#define MUTE 0xa2afbc
#define MINT 0x9deaca
#define EDGE 0x34404b
static int color[ROWS]={0xb4a1f7,0x78b5f6,0x89e4c4,0xff9776,0xf5c574,0x8dd3de};
static int shade(int a,int b,int percent) {
    int c=0,i;
    for(i=0;i<24;i+=8)
        c|=((((a>>i)&255)*(100-percent)+((b>>i)&255)*percent)/100)<<i;
    return c;
}
static HDC dc;
static HFONT fonts[7];
static HBITMAP canvas;
static HGDIOBJ original;
typedef struct { int id,x,y,w,h; } Target;
static Target targets[280];
static int count;
static void box(int x,int y,int w,int h,int c,int radius) {
    if(w<1 || h<1) return;
    SetDCBrushColor(dc,RGBX(c));
    if(radius) RoundRect(dc,x,y,x+w+1,y+h+1,radius,radius);
    else PatBlt(dc,x,y,w,h,PATCOPY);
}
static void txt(int x,int y,int w,int h,const char *s,int c,int f,int align) {
    RECT rect={x,y,x+w,y+h};
    SelectObject(dc,fonts[f]);
    SetTextColor(dc,RGBX(c));
    DrawTextA(dc,s,-1,&rect,DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS|align);
}
static void label(int x,int y,int w,const char *s,int c,int f) {
    txt(x,y,w,24,s,c,f,DT_LEFT);
}
static void region(int id,int x,int y,int w,int h) {
    Target t={id,x,y,w,h};
    targets[count++]=t;
}
static int hit(int x,int y) {
    int i;
    for(i=count-1;i>=0;i--) {
        Target t=targets[i];
        if(x>=t.x && x<t.x+t.w && y>=t.y && y<t.y+t.h) return t.id;
    }
    return -1;
}
static void button(int id,int x,int y,int w,int h,const char *s,int active) {
    int bg=active?active:FILL;
    region(id,x,y,w,h);
    box(x,y,w,h,hover==id?shade(bg,LIGHT,14):bg,10);
    txt(x,y,w,h,s,active?BG:LIGHT,1,DT_CENTER);
}
static void slider(int id,int x,int y,int w,const char *s,int value,int c) {
    char text[16];
    snprintf(text,sizeof text,"%d",value);
    label(x,y,w-34,s,LIGHT,1);
    txt(x,y,w,24,text,c,5,DT_RIGHT);
    region(id,x-4,y+22,w+9,23);
    box(x,y+31,w,4,EDGE,4);
    box(x,y+31,value*w/100,4,c,4);
    box(x+value*w/100-5,y+28,11,11,hover==id?LIGHT:c,12);
}
static void stepper(int id,int x,int y,int w,const char *name,const char *value) {
    label(x,y,w,name,MUTE,0);
    button(id,x,y+26,26,28,"-",0);
    txt(x+26,y+26,w-52,28,value,LIGHT,1,DT_CENTER);
    button(id+1,x+w-26,y+26,26,28,"+",0);
}
static void pattern(int x,int y,int w,int h,int r,int k,int ink) {
    int i;
    if(r!=PAD && !k) { box(x,y+h/2,w,1,ink,0); return; }
    for(i=0;i<16;i++) {
        int a=x+i*w/16,b=x+(i+1)*w/16;
        if(r==PAD) {
            int j;
            for(j=0;j<3;j++) {
                int n=chordNote(song.music.key,k,j*2);
                if(n>64) n-=12;
                box(a,y+h-3-(n-48)*(h-4)/18,b-a,3,ink,0);
            }
        } else if(r==LEAD) {
            int len=k==1?16:k==2?8:k==5?2:4;
            int n=melody[k][(i/len)%4];
            if(!(i%len)) box(a,y+h-4-n*(h-5)/7,w*len/16-2,4,ink,4);
        } else if(r==AIR) {
            int n=2+(int)((h-3)*(0.5f+0.48f*sinf(i*0.68f+k))*(k+1)/6);
            box(a,y+(h-n)/2,b-a-2,n,ink,2);
        } else {
            int mask=r==KICK?kicks[k]:r==KIT?hats[k]:bassRhythm[k];
            int n=(mask&(1<<i)) ? (i%4?h*2/3:h) : 2;
            if(r==KIT && k>=2 && (i==12 || (k>=3 && i==4))) n=h;
            box(a,y+h-n,b-a-2,n,ink,2);
        }
    }
}
enum { START=1,STOP,LOOP,OPEN,SAVE,WAV,HEADER,UNDO,REDO,ALL,ONE,TRACK,PIN,
       STYLE=20,TEMPO=25,BARS=27,KEY=29,LEVEL=32,VEIL,SPACE,HEAT,DENSITY,VARIATION,
       ENERGY=40,SEEK=50,MUTE_ID=60,SOLO=70,SELECT=80,TILE=100,CHOICE=160 };
static void tileName(char *out,int r,int k) {
    if(r==PAD) {
        int n=chordNote(song.music.key,k,0)%12;
        sprintf(out,"%s%s",keys[n],k==0 || k>=4?"m":"");
    } else strcpy(out,labels[r][k]);
}
static void draw(void) {
    int r,c,i;
    int accent=color[sel], pin=song.lock[sel][col];
    char s[120];
    count=0;
    box(0,0,W,H,BG,0);
    box(0,0,W,76,PANEL,0);
    for(i=0;i<7;i++) {
        int h=12+((i*13)%5)*6;
        box(27+6*i,38-h/2,4,h,MINT,4);
    }
    label(80,24,112,dirty?"Loom *":"Loom",LIGHT,4);
    button(START,190,19,104,38,playing?"Pausa":"Reproducir",MINT);
    button(STOP,302,19,58,38,"Inicio",0);
    button(LOOP,368,19,89,38,"Bucle",loop?MINT:0);
    i=position/LOOM_RATE; c=length()/LOOM_RATE;
    sprintf(s,"%02d:%02d  /  %02d:%02d",i/60,i%60,c/60,c%60);
    label(480,26,193,s,LIGHT,6);
    button(UNDO,686,20,82,36,"Deshacer",0);
    button(REDO,774,20,76,36,"Rehacer",0);
    button(OPEN,873,20,68,36,"Abrir",0);
    button(SAVE,947,20,83,36,"Guardar",0);
    button(WAV,1049,20,127,36,"Exportar WAV",0);
    button(HEADER,1183,20,111,36,"Exportar C",0);

    label(26,91,254,"COMPOSICIÓN",MUTE,0);
    for(i=0;i<3;i++) button(STYLE+i,26+i*93,120,87,32,styles[i],song.style==i?MINT:0);
    sprintf(s,"%d",song.music.bpm);
    stepper(TEMPO,332,96,116,"BPM",s);
    sprintf(s,"%d",song.music.bars);
    stepper(BARS,473,96,136,"COMPASES",s);
    sprintf(s,"%sm",keys[song.music.key]);
    stepper(KEY,634,96,118,"TONALIDAD",s);
    label(791,95,160,"SEMILLA",MUTE,0);
    sprintf(s,"%08X",song.seed);
    label(791,122,145,s,LIGHT,6);
    button(ALL,936,103,127,46,"Regenerar",MINT);
    box(24,178,1040,480,PANEL,16);
    label(42,193,137,"ENERGÍA",MUTE,0);
    label(42,220,140,"Por sección",LIGHT,2);
    for(c=0;c<COLS;c++) {
        int x=191+c*108,y=250-song.energy[c]*42/100;
        int ink=col==c?MINT:MUTE;
        txt(x,185,101,21,sections[c],ink,1,DT_CENTER);
        box(x,209,101,42,0x222b32,6);
        box(x,y,101,251-y,shade(BG,ink,24),4);
        box(x,y,101,3,ink,2);
        region(ENERGY+c,x,205,101,49);
        i=boundary(c)/LOOM_RATE;
        sprintf(s,"%02d:%02d",i/60,i%60);
        label(x+3,253,84,s,ink,5);
    }
    region(SEEK,191,254,864,23);
    for(r=0;r<ROWS;r++) {
        int y=279+62*r,ink=color[r];
        int muted=solo>=0?solo!=r:song.music.mute[r];
        if(sel==r) box(31,y,151,56,shade(BG,ink,13),8);
        box(39,y+8,4,40,ink,4);
        label(51,y+1,123,names[r],muted?MUTE:LIGHT,2);
        region(SELECT+r,31,y,150,56);
        button(MUTE_ID+r,51,y+28,28,21,"M",song.music.mute[r]?0xff9876:0);
        button(SOLO+r,84,y+28,28,21,"S",solo==r?ink:0);
        sprintf(s,"%d%%",song.music.volume[r]);
        label(122,y+27,54,s,MUTE,5);
        for(c=0;c<COLS;c++) {
            int x=191+108*c,k=song.music.tile[r][c],id=TILE+r*8+c;
            int active=r==sel && c==col,off=muted || (!k && r!=PAD);
            int fg=off?0x687785:ink,fill=shade(BG,ink,off?4:hover==id?28:16);
            region(id,x,y,102,56);
            if(active) box(x-2,y-2,106,60,ink,10);
            box(x,y,102,56,fill,9);
            tileName(s,r,k);
            if(r==BASS && k==3) strcpy(s,"Contra");
            txt(x+7,y+3,88,21,s,off?MUTE:LIGHT,0,DT_LEFT);
            pattern(x+8,y+28,86,20,r,k,fg);
            if(song.lock[r][c]) {
                box(x+86,y+7,9,10,ink,6);
                box(x+88,y+9,5,8,fill,3);
                box(x+84,y+12,13,9,ink,3);
            }
        }
    }
    i=191+(int)(864.0*position/length());
    box(i-1,261,2,389,LIGHT,0);
    box(i-4,258,8,7,LIGHT,3);
    box(1082,94,212,564,PANEL,16);
    label(1100,109,180,"BLOQUE ACTIVO",MUTE,0);
    sprintf(s,"%s  /  %02d",names[sel],col+1);
    label(1100,143,184,s,accent,3);
    button(PIN,1100,183,176,34,pin?"Fijado  ·  Liberar":"Fijar bloque",pin?accent:0);
    button(ONE,1100,225,176,34,"Variar bloque",0);
    button(TRACK,1100,267,176,34,"Variar pista",0);
    slider(LEVEL,1100,317,174,"Volumen de pista",song.music.volume[sel],accent);
    box(1100,375,174,1,EDGE,0);
    label(1100,390,180,"SONIDO",MUTE,0);
    slider(VEIL,1100,422,174,"Distancia batería",song.music.veil,MINT);
    slider(SPACE,1100,474,174,"Reverberación",song.music.space,MINT);
    slider(HEAT,1100,526,174,"Armónicos",song.music.warmth,MINT);
    label(1100,585,176,"M    Silenciar pista",MUTE,1);
    label(1100,610,176,"S     Escuchar sola",MUTE,1);

    sprintf(s,"PATRONES   /   %s",names[sel]);
    label(27,672,300,s,accent,0);
    label(338,672,450,"+   Ajusta los vecinos incompatibles que estén libres",MUTE,1);
    for(i=0;i<6;i++) {
        int x=26+129*i,active=song.music.tile[sel][col]==i;
        tileName(s,sel,i);
        region(CHOICE+i,x,704,121,66);
        box(x,704,121,66,active?accent:hover==CHOICE+i?EDGE:FILL,10);
        if(sel==BASS && i==3) strcpy(s,"Contra");
        label(x+10,708,97,s,active?BG:LIGHT,1);
        if(conflicts(&song,sel,col,i)) label(x+103,708,17,"+",0xf5c574,2);
        pattern(x+11,738,98,22,sel,i,active?BG:accent);
    }
    box(814,675,480,95,PANEL,12);
    label(834,680,440,"AL REGENERAR",MUTE,0);
    slider(DENSITY,834,710,204,"Densidad",song.density,MINT);
    slider(VARIATION,1064,710,207,"Variación",song.variation,MINT);
    box(0,787,W,43,PANEL,0);
    label(26,796,760,status,LIGHT,1);
    txt(805,796,488,24,"Espacio   Play     ·     Clic derecho   Fijar     ·     Arrastrar   Copiar",MUTE,1,DT_RIGHT);
    if(source>=0 && abs(mouseX-downX)+abs(mouseY-downY)>8) {
        box(mouseX-46,mouseY-16,92,32,accent,9);
        tileName(s,sel,song.music.tile[sel][source%8]);
        txt(mouseX-46,mouseY-16,92,32,s,BG,0,DT_CENTER);
    }
}

static int limit(int x,int a,int b) { return x<a?a:x>b?b:x; }
static void reroll(int row,int column) {
    Project trial=song;
    randomStep(&trial.seed);
    if(!generate(&trial,row,column)) {
        say("No hay otra combinación compatible. Libera un bloque vecino o cambia su patrón.");
        return;
    }
    song=trial;
    commit();
    if(playing) player.step=-1;
    say("Variación generada. Se conservan los bloques fijados y su armonía.");
}
static void changeSlider(int id,int x,int y) {
    int i;
    for(i=0;i<count;i++) if(targets[i].id==id) {
        Target t=targets[i];
        int value=limit((x-t.x-4)*100/(t.w-9),0,100);
        if(id>=ENERGY && id<ENERGY+8) {
            song.energy[id-ENERGY]=(unsigned char)limit((250-y)*100/42,0,100);
            say("Pulsa Regenerar para aplicar la curva de energía. Los bloques fijados se mantienen.");
        } else if(id==SEEK) {
            col=limit((x-191)/108,0,7);
            seek(limit((int)((x-191)/864.0*length()),0,length()-1));
        } else if(id==LEVEL) song.music.volume[sel]=(unsigned char)value;
        else if(id==VEIL) song.music.veil=value;
        else if(id==SPACE) song.music.space=value;
        else if(id==HEAT) song.music.warmth=value;
        else if(id==DENSITY) song.density=value;
        else if(id==VARIATION) song.variation=value;
        return;
    }
}
static void place(int r,int c,int k) {
    int result=insertTile(&song,r,c,k);
    if(!result) { say("Bloque protegido o vecino incompatible. Prueba a liberar el candado."); return; }
    sel=r; col=c;
    commit();
    if(playing) player.step=-1;
    say(result==2?"Patrón aplicado con ajuste de vecinos. Ctrl+Z para deshacer.":"Patrón aplicado. Fíjalo para conservarlo al regenerar.");
}
static void action(int id) {
    int dir=(id-TEMPO)%2 ? 1 : -1;
    if(id==START) play();
    else if(id==STOP) { playing=0; seek(0); }
    else if(id==LOOP) { loop=!loop; if(loop) seek(boundary(col)); }
    else if(id>=OPEN && id<=HEADER) fileAction(id-SAVE);
    else if(id==UNDO || id==REDO) undo(id==UNDO?-1:1);
    else if(id==ALL) reroll(-1,-1);
    else if(id==ONE) {
        if(song.lock[sel][col] || (sel==PAD && (song.lock[BASS][col] || song.lock[LEAD][col])))
            say("Bloque fijado o armonía protegida por el bajo o la melodía.");
        else reroll(sel,col);
    }
    else if(id==TRACK) reroll(sel,-1);
    else if(id==PIN) {
        song.lock[sel][col]^=1;
        say(song.lock[sel][col]?"Bloque protegido al regenerar.":"Bloque liberado.");
    }
    else if(id>=STYLE && id<STYLE+3) {
        Project p=initial(id-STYLE);
        int r,c;
        for(r=0;r<ROWS;r++) for(c=0;c<COLS;c++)
            if(song.lock[r][c] || (r==PAD && (song.lock[BASS][c] || song.lock[LEAD][c]))) {
                p.lock[r][c]=song.lock[r][c];
                p.music.tile[r][c]=song.music.tile[r][c];
            }
        if(generate(&p,-1,-1)) { song=p; solo=-1; say("Estilo aplicado. Puedes volver atrás con Ctrl+Z."); }
        else say("Hay bloques fijados incompatibles.");
    }
    else if(id>=TEMPO && id<=TEMPO+1) song.music.bpm=limit(song.music.bpm+dir*((GetKeyState(VK_SHIFT)&0x8000)?5:1),60,160);
    else if(id>=BARS && id<=BARS+1) song.music.bars=limit(song.music.bars+dir,1,8);
    else if(id>=KEY && id<=KEY+1) song.music.key=(song.music.key+dir+12)%12;
    else if(id>=MUTE_ID && id<MUTE_ID+ROWS) song.music.mute[id-MUTE_ID]^=1;
    else if(id>=SOLO && id<SOLO+ROWS) solo=solo==id-SOLO?-1:id-SOLO;
    else if(id>=SELECT && id<SELECT+ROWS) sel=id-SELECT;
    else if(id>=CHOICE && id<CHOICE+6) place(sel,col,id-CHOICE);
    else if(id>=TILE && id<TILE+48) {
        sel=(id-TILE)/8; col=(id-TILE)%8;
        if(loop) seek(boundary(col));
        say("Elige un patrón abajo. Doble clic para escuchar desde esta sección.");
    }
    commit();
}
static void mouse(LPARAM lp) {
    mouseX=MulDiv(GET_X_LPARAM(lp),W,clientW);
    mouseY=MulDiv(GET_Y_LPARAM(lp),H,clientH);
    hover=hit(mouseX,mouseY);
}
static void paint(HDC target) {
    draw();
    SaveDC(dc);
    SetMapMode(dc,MM_TEXT);
    BitBlt(target,0,0,clientW,clientH,dc,0,0,SRCCOPY);
    RestoreDC(dc,-1);
}
static void resize(HDC screen,int w,int h) {
    if(canvas) { SelectObject(dc,original); DeleteObject(canvas); }
    clientW=w; clientH=h;
    canvas=CreateCompatibleBitmap(screen,w,h);
    original=SelectObject(dc,canvas);
    SetMapMode(dc,MM_ANISOTROPIC);
    SetWindowExtEx(dc,W,H,NULL);
    SetViewportExtEx(dc,w,h,NULL);
    SelectObject(dc,GetStockObject(NULL_PEN));
    SelectObject(dc,GetStockObject(DC_BRUSH));
    SetBkMode(dc,TRANSPARENT);
}
static LRESULT CALLBACK events(HWND hwnd,UINT m,WPARAM wp,LPARAM lp) {
    switch(m) {
    case WM_GETMINMAXINFO:
        ((MINMAXINFO*)lp)->ptMinTrackSize.x=1010;
        ((MINMAXINFO*)lp)->ptMinTrackSize.y=680;
        return 0;
    case WM_SIZE:
        if(wp!=SIZE_MINIMIZED && dc) {
            HDC screen=GetDC(hwnd);
            resize(screen,LOWORD(lp),HIWORD(lp));
            ReleaseDC(hwnd,screen);
        }
        break;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC h=BeginPaint(hwnd,&ps);
        if(canvas) paint(h);
        EndPaint(hwnd,&ps);
        return 0;
    }
    case WM_ERASEBKGND:return 1;
    case WM_TIMER:
        if(!playing) return 0;
        pump(); break;
    case WM_MOUSEMOVE: {
        int prior=hover;
        mouse(lp);
        if(drag>=0) changeSlider(drag,mouseX,mouseY);
        if(prior==hover && drag<0 && source<0) return 0;
        break;
    }
    case WM_LBUTTONDBLCLK:
    case WM_LBUTTONDOWN:
        mouse(lp);
        if((hover>=LEVEL && hover<=VARIATION) || (hover>=ENERGY && hover<ENERGY+8) || hover==SEEK) {
            SetCapture(hwnd); drag=hover; changeSlider(drag,mouseX,mouseY);
        } else if(hover>=TILE && hover<TILE+48) {
            action(hover);
            if(m==WM_LBUTTONDBLCLK) { seek(boundary(col)); if(!playing) play(); }
            else { SetCapture(hwnd); source=hover-TILE; downX=mouseX; downY=mouseY; }
        } else if(hover>=0) action(hover);
        break;
    case WM_RBUTTONDOWN:
        mouse(lp);
        if(hover>=TILE && hover<TILE+48) { action(hover); action(PIN); }
        break;
    case WM_LBUTTONUP:
        mouse(lp);
        if(source>=0 && hover>=TILE && hover<TILE+48 && hover!=TILE+source) {
            if((hover-TILE)/8==source/8) place(source/8,(hover-TILE)%8,song.music.tile[source/8][source%8]);
            else say("Copia patrones dentro de la misma pista.");
        }
        drag=source=-1; ReleaseCapture(); commit(); break;
    case WM_CAPTURECHANGED: drag=source=-1; commit(); break;
    case WM_KEYDOWN:
        if(drag>=0 || source>=0) return 0;
        if(GetKeyState(VK_CONTROL)&0x8000) {
            if(wp=='Z') action(UNDO);
            if(wp=='Y') action(REDO);
            if(wp=='O') action(OPEN);
            if(wp=='S') action(SAVE);
        } else {
            if(wp==VK_SPACE) action(START);
            if(wp==VK_HOME) action(STOP);
            if(wp=='L') action(LOOP);
            if(wp=='G') action(ALL);
            if(wp=='F') action(PIN);
            if(wp=='R') action(ONE);
            if(wp=='M') action(MUTE_ID+sel);
            if(wp=='S') action(SOLO+sel);
            if(wp>=VK_LEFT && wp<=VK_DOWN) {
                sel=limit(sel+(wp==VK_DOWN)-(wp==VK_UP),0,5);
                col=limit(col+(wp==VK_RIGHT)-(wp==VK_LEFT),0,7);
                if(loop) seek(boundary(col));
            }
        }
        break;
    case WM_CLOSE: if(canLeave()) DestroyWindow(hwnd); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    default: return DefWindowProcA(hwnd,m,wp,lp);
    }
    InvalidateRect(hwnd,NULL,FALSE);
    return 0;
}

static void graphics(void) {
    int i;
    const int sizes[]={13,15,17,21,30,14,20};
    dc=CreateCompatibleDC(NULL);
    for(i=0;i<7;i++)
        fonts[i]=CreateFontA(-sizes[i],0,0,0,i>=5?500:600,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,i>=5?"Consolas":"Segoe UI");
}
static int selfTest(void) {
    int i,r,c;
    BITMAPFILEHEADER hdr={0};
    BITMAPINFO info={0};
    unsigned char *pixels=malloc(W*H*4);
    HDC screen=GetDC(NULL);
    FILE *f;
    for(i=1;i<=180;i++) {
        Project test=initial(i%3),again;
        Wave w;
        test.seed=i*1337; test.lock[LEAD][2]=1;
        again=test;
        if(!generate(&test,-1,-1) || !valid(&test) ||
           test.music.tile[LEAD][2]!=again.music.tile[LEAD][2] ||
           test.music.tile[PAD][2]!=again.music.tile[PAD][2]) return 3;
        if(!generate(&again,-1,-1) || memcmp(&again.music,&test.music,sizeof test.music)) return 4;
        for(r=0;r<ROWS;r++) for(c=0;c<COLS;c++)
            w.bits[r][c]=(unsigned char)(1<<test.music.tile[r][c]);
        if(!propagate(&w)) return 5;
    }
    for(i=0;i<ROWS*COLS*TILES;i++) {
        Project test=song;
        int k=i%6, y=i/48, x=(i/6)%8;
        if(insertTile(&test,y,x,k)) {
            if(test.music.tile[y][x]!=k) return 10;
            for(r=0;r<ROWS;r++) for(c=0;c<COLS;c++)
                if(conflicts(&test,r,c,test.music.tile[r][c])) return 11;
        }
    }
    resize(screen,W,H);
    draw();
    SelectObject(dc,original);
    info.bmiHeader.biSize=40; info.bmiHeader.biWidth=W; info.bmiHeader.biHeight=-H;
    info.bmiHeader.biPlanes=1; info.bmiHeader.biBitCount=32;
    GetDIBits(dc,canvas,0,H,pixels,&info,DIB_RGB_COLORS);
    hdr.bfType=0x4d42; hdr.bfSize=54+W*H*4; hdr.bfOffBits=54;
    f=fopen("loom.bmp","wb"); if(!f) return 6;
    fwrite(&hdr,sizeof hdr,1,f); fwrite(&info,40,1,f); fwrite(pixels,W*H*4,1,f);
    fclose(f); free(pixels); ReleaseDC(NULL,screen);
    if(!writeFile("loom.loom",0) || !loadFile("loom.loom") || !writeFile("loom.h",2)) return 7;
    action(PIN); action(ALL); action(UNDO); action(UNDO);
    if(memcmp(&song,&saved,sizeof song)) return 8;
    if(!writeFile("loom.wav",1)) return 9;
    return 0;
}
int WINAPI WinMain(HINSTANCE app,HINSTANCE prev,LPSTR args,int show) {
    int i;
    MSG msg;
    WNDCLASSA wc={0};
    WAVEFORMATEX fmt={WAVE_FORMAT_PCM,2,LOOM_RATE,LOOM_RATE*4,4,16,0};
    RECT work;
    (void)prev; (void)args;
    SetProcessDPIAware();
    history[0]=song=saved=initial(0);
    graphics();
    if(strstr(GetCommandLineA(),"--test")!=NULL) return selfTest();
    wc.style=CS_DBLCLKS;
    wc.lpfnWndProc=events; wc.hInstance=app; wc.lpszClassName="LoomComposer";
    wc.hCursor=LoadCursor(NULL,IDC_ARROW);
    RegisterClassA(&wc);
    SystemParametersInfoA(SPI_GETWORKAREA,0,&work,0);
    window=CreateWindowA(wc.lpszClassName,"Loom    /    LazyTool Music",WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,CW_USEDEFAULT,min(W+16,work.right-work.left),min(H+39,work.bottom-work.top),
        NULL,NULL,app,NULL);
    if(!window) return 1;
    if(!waveOutOpen(&device,WAVE_MAPPER,&fmt,0,0,CALLBACK_NULL)) {
        for(i=0;i<BUFFERS;i++) {
            headers[i].lpData=(LPSTR)audio[i]; headers[i].dwBufferLength=sizeof audio[i];
            waveOutPrepareHeader(device,&headers[i],sizeof(WAVEHDR));
        }
    } else say("Sin dispositivo de audio. La exportación WAV sigue disponible.");
    seek(0);
    ShowWindow(window,show);
    SetTimer(window,1,16,NULL);
    while(GetMessageA(&msg,NULL,0,0)>0) { TranslateMessage(&msg); DispatchMessageA(&msg); }
    if(device) {
        waveOutReset(device);
        for(i=0;i<BUFFERS;i++) waveOutUnprepareHeader(device,&headers[i],sizeof(WAVEHDR));
        waveOutClose(device);
    }
    return 0;
}

