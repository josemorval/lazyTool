float pbdRand(float2 q) {
    float3 a = frac(q.xyx * float3(.1031, .103, .0973));
    a += dot(a, a.yzx + 33.33);
    return frac((a.x + a.y) * a.z);
}
// ORBITAL. One workgroup owns the whole contact island. A frame stores
// position/radius and velocity/impact so random seeks only need a buffer read.
struct Body {
    float4 pr;
    float4 vi;
};
RWStructuredBuffer<Body> trajectory : register(u1);
StructuredBuffer<Body> states : register(t8);
Buffer<float2> drive : register(t5);
#define BALLS 48
#define HZ 90
groupshared float4 predicted[BALLS];
groupshared float3 speed[BALLS];

float massInv(float radius) {
    return rcp(.012 + radius * radius * radius);
}

[numthreads(BALLS, 1, 1)] void solveCS(uint id : SV_GroupIndex) {
    uint first = (uint)passData.x;
    float3 seed = float3(pbdRand(id + 17), pbdRand(id + 51), pbdRand(id + 123));
    float side = (id & 1) ? 1 : -1;
    Body b;
    if (first == 0) {
        float3 lattice = float3(side * (2.45 + (id / 2) % 3 * 1.24),
                                ((id / 6) % 4 - 1.5) * 1.17, (id / 24 - .5) * 1.31);
        float radius = id < 2 ? .55 : .105 + .36 * seed.x * seed.x;
        b.pr = float4(lattice + (seed - .5) * .11, radius);
        b.vi = float4((seed.yzx - .5) * .56, 0);
        trajectory[id] = b;
    } else
        b = trajectory[first * BALLS + id];
    float im = massInv(b.pr.w);
    [loop] for (uint stepIndex = first + 1; stepIndex <= (uint)passData.y; stepIndex++) {
        float t = stepIndex / (float)HZ;
        float2 control = drive[stepIndex] * pbdParams.xy;
        float3 pos = b.pr.xyz;
        float3 v = b.vi.xyz;
        // Two moving attraction centres draw apart, then converge again.
        float split = 2.65 * (smoothstep(5, 8, t) - smoothstep(9, 11.8, t)) +
                      2.15 * (smoothstep(14, 17, t) - smoothstep(18, 21, t));
        float3 axis = normalize(float3(cos(.29 * t), .46 * sin(.63 * t), sin(.29 * t)));
        float3 goal = side * axis * split * pbdParams.z;
        float3 d = goal - pos;
        float3 current = cross(axis, pos) * .47 +
                         float3(sin(1.7 * t + id), cos(t * 1.9 + id), sin(t + id * 3)) * .67;
        v += (control.x * 3.35 * d * rsqrt(dot(d, d) + .64) + current * pbdParams.w -
              v * .43) /
             HZ;
        v *= min(1, 6 / max(.001, length(v)));
        float3 p = pos + v / HZ;
        speed[id] = v;
        float3 bounce = 0;
        float hit = b.vi.w * .94;
        [loop] for (int iteration = 0; iteration < 10; iteration++) {
            predicted[id] = float4(p, b.pr.w);
            GroupMemoryBarrierWithGroupSync();
            float3 correction = 0;
            [loop] for (uint j = 0; j < BALLS; j++) {
                float4 other = predicted[j];
                float3 n = p - other.xyz;
                float r = b.pr.w + other.w;
                float ds = dot(n, n);
                if (j != id && ds < r * r) {
                    float len = sqrt(max(ds, 1e-10));
                    n /= len;
                    float weight = im / (im + massInv(other.w));
                    correction += n * ((r - len) * weight);
                    if (iteration == 0) {
                        float approach = max(0, dot(speed[j] - v, n));
                        hit = max(hit, saturate(approach * .48));
                        bounce += weight * n *
                                  max(0, approach * (1 + min(.92, .62 * control.y)) -
                                             (r - len) * HZ);
                    }
                }
            }
            GroupMemoryBarrierWithGroupSync();
            p += correction * .82;
        }
        b.pr.xyz = p;
        b.vi = float4((p - pos) * HZ + bounce, hit);
        trajectory[stepIndex * BALLS + id] = b;
        GroupMemoryBarrierWithGroupSync();
    }
}

Body sampleBody(uint i) {
    i %= BALLS;
    float t = eyeTime.w * HZ;
    uint k = (uint)t * BALLS + i;
    Body b = states[k], next = states[k + BALLS];
    b.pr = lerp(b.pr, next.pr, frac(t));
    b.vi = lerp(b.vi, next.vi, frac(t));
    return b;
}
