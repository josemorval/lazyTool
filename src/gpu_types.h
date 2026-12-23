#pragma once
enum { SimHz=90 };
// Shared numeric layout for editor and standalone runtime.
enum GpuKind { GEmpty, Surface, Generate, Modify, Material, Draw, Backdrop, Texture, Filter, Camera, LoadBuffer, Pbd, SharedCode, Ribbon, Store, Recall, Dispatch, Feedback, Particles, Canvas, Snapshot, Indirect, EventDef, EventCall, Directional=25, BounceGI, Volume, FxFocus, FxBloom, FxLens, FxTone, FxFilm, FxFinish, FxShutter, FxFringe, FxScene, FxOutput, LayoutFrame, Spotlight, GEnd };
enum { MaxEventIterations=128, GCols=8, GRows=32, GGrid=GCols*GRows, GShots=512, GSize=GGrid+GShots, MaxBodies=1024, GMax=65535*64, GResources=8,
       GImages=128-24, TexLimit=16384, MeshLimit=26754, SegmentLimit=16777216 };
// Material.count is serialized with the operator and packed into the standalone player.
enum MaterialBlend { BlendOpaque, BlendAdd, BlendAlpha, BlendPremul, BlendCount };
typedef struct { int kind, count; float arg[4], aim[4]; int ease; } GpuOp;
