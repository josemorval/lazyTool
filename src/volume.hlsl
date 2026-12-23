// @params Density|Reach|Forward|Dust
// @help March from the camera to the visible surface. Directional shadows carve the shafts. Use more samples to reduce grain.
float2 ndc = (uv * 2 - 1) * float2(rightAspect.w, -1) / forwardLens.w;
float3 ray = normalize(forwardLens.xyz + rightAspect.xyz * ndc.x + upFocus.xyz * ndc.y);
float depth = inputFrame.SampleLevel(linearClamp, uv, 0).a;
float reach = min(max(.001, k.y), depth / max(.001, dot(ray, forwardLens.xyz)));
float ds = reach / passData.y;
float jitter = hash(dot(floor(uv * float2(1280, 720)), float2(17, 57)));
float transmission = 1;
float3 scattered = 0;
float g = clamp(k.z, -.92, .92);
[loop] for (int j = 0; j < (int)passData.y; j++) {
    float3 pos = eyeTime.xyz + ray * ((j + jitter) * ds);
    float density =
        max(0, k.x) *
        (1 + saturate(k.w) * sin(pos.y * 4 + sin(pos.x * 3 + time * .4) + pos.z * .78));
    float opacity = 1 - exp(-density * ds);
    float3 light = 0;
    [unroll] for (int h = 0; h < 2; h++) {
        SunData sun = suns[h];
        if (sun.dir.w > 0) {
            float attenuation;
            float3 L = lightVector(sun,pos,attenuation);
            float3 q = sunProject(sun, pos);
            float visibility = 1;
            if (sun.axisY.w > 0 && max(abs(q.x), abs(q.y)) < .5 && abs(q.z) < .5) {
                float lit = sunShadow[h].SampleCmpLevelZero(
                    sunCompare, .5 + q.xy * float2(1, -1), .5 + q.z - .0004);
                visibility = lerp(1, lit, sun.axisY.w);
            }
            float phase =
                (1 - g * g) * pow(max(.006, 1 + g * g - 2 * g * dot(ray, L)), -1.5);
            light += sun.tint.rgb * sun.dir.w * visibility * phase * attenuation * .25;
        }
    }
    scattered += light * opacity * transmission;
    transmission *= 1 - opacity;
}
return color * transmission + scattered;
