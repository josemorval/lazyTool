#pragma once
#include "../gpu_types.h"

enum { PageItems=1024, ProfileSlots=GGrid+1 };
typedef struct {
    int count,first,rows,width,height;
    ID3D11ShaderResourceView *texture;
    float data[PageItems][8];
    float ms[ProfileSlots];
    int samples,failed,readError;
} Monitor;
#ifdef __cplusplus
extern "C" Monitor *monitorFrame(int slot,int first,int profile,int reset);
#else
static Monitor stats;
static int watched=-1,offset,readPending,readRows,readStart;
static ID3D11Buffer *stagingItems;
static ID3D11Query *interval,*ticks[ProfileSlots][2];
static int measured[ProfileSlots],pending,recording;

// The scene and mirror are reused by subsequent passes. Preserve just the watched result.
static void captureLevel(int slot,Target *source,int level) {
    static Target copies[Layers+1];
    Target *copy=&copies[level];
    ID3D11Resource *src,*dst;
    if(slot!=watched) return;
    if(!copy->srv && !target(copy,WIDTH>>level,HEIGHT>>level)) return;
    ID3D11RenderTargetView_GetResource(source->rt,&src);
    ID3D11RenderTargetView_GetResource(copy->rt,&dst);
    ID3D11DeviceContext_CopyResource(ctx,dst,src);
    ID3D11Resource_Release(src);
    ID3D11Resource_Release(dst);
    stats.texture=copy->srv;stats.width=WIDTH>>level;stats.height=HEIGHT>>level;
}
static void capturePass(int slot,Target *source) {
    captureLevel(slot,source,0);
}
static int makeQuery(ID3D11Query **q,D3D11_QUERY type) {
    D3D11_QUERY_DESC desc={type,0};
    if(!*q && FAILED(ID3D11Device_CreateQuery(device,&desc,q))) {
        stats.failed=1;
        return 0;
    }
    return 1;
}
static void stamp(int slot,int end) {
    if(recording && !stats.failed && makeQuery(&ticks[slot][end],D3D11_QUERY_TIMESTAMP)) {
        ID3D11DeviceContext_End(ctx,(ID3D11Asynchronous*)ticks[slot][end]);
        measured[slot]=end;
    }
}
static int queryResult(ID3D11Query *q,void *out,UINT bytes) {
    HRESULT hr=ID3D11DeviceContext_GetData(ctx,(ID3D11Asynchronous*)q,out,bytes,D3D11_ASYNC_GETDATA_DONOTFLUSH);
    if(FAILED(hr)) stats.failed=1;
    return hr==S_OK;
}
static void pollTimes(void) {
    D3D11_QUERY_DATA_TIMESTAMP_DISJOINT freq;
    float times[ProfileSlots];
    int i;
    if(!pending || stats.failed || !queryResult(interval,&freq,sizeof freq)) return;
    if(freq.Disjoint || !freq.Frequency) {pending=0;return;}
    for(i=0;i<ProfileSlots;i++) {
        times[i]=-1;
        if(measured[i]) {
            UINT64 a,b;
            if(!queryResult(ticks[i][0],&a,sizeof a) || !queryResult(ticks[i][1],&b,sizeof b)) return;
            times[i]=(float)((double)(b-a)*1000.0/(double)freq.Frequency);
        }
    }
    if(pending==1) {
        memcpy(stats.ms,times,sizeof times);
        stats.samples++;
    }
    pending=0;
}
static void finishMonitor(void) {
    if(recording) {
        ID3D11DeviceContext_End(ctx,(ID3D11Asynchronous*)interval);
        pending=1;
        recording=0;
    }
}
static void inspectItems(ID3D11Buffer *src,int count) {
    D3D11_BUFFER_DESC desc={0};
    D3D11_BOX range={0,0,0,0,1,1};
    stats.count=count;
    if(readPending || offset>=count) return;
    if(!stagingItems) {
        desc.ByteWidth=sizeof stats.data;
        desc.Usage=D3D11_USAGE_STAGING;
        desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        if(FAILED(ID3D11Device_CreateBuffer(device,&desc,0,&stagingItems))) {
            stats.readError=1;return;
        }
    }
    readStart=offset;
    readRows=count-offset<PageItems?count-offset:PageItems;
    range.left=offset*32;
    range.right=(offset+readRows)*32;
    ID3D11DeviceContext_CopySubresourceRegion(ctx,(ID3D11Resource*)stagingItems,0,0,0,0,
                                             (ID3D11Resource*)src,0,&range);
    readPending=1;
}
Monitor *monitorFrame(int slot,int first,int profile,int reset) {
    if(reset || watched!=slot || first!=offset) {
        stats.rows=stats.readError=0;
        if(readPending) readPending=2;
    }
    if(reset || !profile) {
        stats.samples=0;
        if(pending) pending=2;
    }
    watched=slot;offset=first;
    stats.count=0;stats.texture=0;
    if(readPending) {
        D3D11_MAPPED_SUBRESOURCE map;
        HRESULT hr=ID3D11DeviceContext_Map(ctx,(ID3D11Resource*)stagingItems,0,D3D11_MAP_READ,D3D11_MAP_FLAG_DO_NOT_WAIT,&map);
        if(SUCCEEDED(hr)) {
            if(readPending==1) {
                stats.first=readStart;stats.rows=readRows;
                memcpy(stats.data,map.pData,readRows*32);
            }
            ID3D11DeviceContext_Unmap(ctx,(ID3D11Resource*)stagingItems,0);
            readPending=0;
        } else if(hr!=DXGI_ERROR_WAS_STILL_DRAWING) {stats.readError=1;readPending=0;}
    }
    pollTimes();
    if(profile && !pending && !stats.failed && makeQuery(&interval,D3D11_QUERY_TIMESTAMP_DISJOINT)) {
        memset(measured,0,sizeof measured);
        ID3D11DeviceContext_Begin(ctx,(ID3D11Asynchronous*)interval);
        recording=1;
    }
    return &stats;
}
#endif
