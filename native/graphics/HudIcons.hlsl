// Atlas indices plus one, in the order defined by hudTiles().
Texture2D<float> hudBindings : register(t70);
bool NearRGB(Texture2D<float4> src, int2 p, float3 rgb) {
    return all(abs(src.Load(int3(p,0)).rgb * 255.0 - rgb) < 15.0);
}

bool DrawHud(out float4 color, Texture2D<float4> src, SamplerState smp,
              float2 uv, float2 position, float mode) {
    if (DrawEditorIcon(color, src, smp, uv, position, mode)) return true;
    uint w,h;
    src.GetDimensions(w,h);
    if (w != h || (w != 120 && w != 48)) return false;
    uint cols,rows;
    hudBindings.GetDimensions(cols,rows);
    if (cols != 8 || rows != 1) return false;
    int slot = 0;
    float2 local = uv;
    if (w == 48) {
        // Restrict literal X/Y to the 1080p menu footer for this calibration.
        if (position.y < 971 || position.y >= 1021) return false;
        if (NearRGB(src,int2(18,17),float3(99,170,222)) &&
            NearRGB(src,int2(18,32),float3(99,174,222)) &&
            NearRGB(src,int2(29,32),float3(99,174,231)) &&
            NearRGB(src,int2(29,17),float3(99,174,222))) slot = 6;
        else if (NearRGB(src,int2(18,17),float3(239,223,107)) &&
                 NearRGB(src,int2(24,24),float3(231,219,107)) &&
                 NearRGB(src,int2(29,17),float3(231,219,107)) &&
                 NearRGB(src,int2(24,32),float3(214,199,99))) slot = 7;
        else return false;
    } else {
        bool stance = NearRGB(src,int2(26,59),float3(132,182,222)) &&
                      NearRGB(src,int2(59,21),float3(231,215,115)) &&
                      NearRGB(src,int2(94,58),float3(222,117,123)) &&
                      NearRGB(src,int2(60,98),float3(165,215,165));
        bool ammo = NearRGB(src,int2(21,53),float3(132,178,214)) &&
                    NearRGB(src,int2(30,66),float3(132,178,214)) &&
                    NearRGB(src,int2(55,16),float3(222,211,107)) &&
                    NearRGB(src,int2(60,28),float3(222,207,107));
        if (!stance && !ammo) return false;
        float2 p = uv*120 - 60;
        float2 center;
        if (abs(p.x) > abs(p.y)) {
            if (p.x > 0 && !stance) return false;
            center = float2(p.x > 0 ? 34 : -34,0);
            slot = stance ? (p.x > 0 ? 5 : 2) : 0;
        } else {
            if (p.y > 0 && !stance) return false;
            center = float2(0,p.y > 0 ? 36 : -36);
            slot = stance ? (p.y > 0 ? 4 : 3) : 1;
        }
        local = (p-center)/36.0 + 0.5;
        if (any(local < 0) || any(local > 1)) return false;
    }
    float tile = round(hudBindings.Load(int3(slot, 0, 0)) * 255) - 1;
    if (tile < 0 || tile >= 155) return false;
    float2 cell = float2(fmod(tile,16),floor(tile/16));
    return DrawEditorIcon(color, src, smp, 8 + 2*cell + local, position, mode);
}
