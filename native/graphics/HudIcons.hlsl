// Atlas indices plus one, in the order defined by hudTiles().
Texture2D<float> hudBindings : register(t70);
bool NearRGB(Texture2D<float4> src, int2 p, float3 rgb) {
    return all(abs(src.Load(int3(p,0)).rgb * 255.0 - rgb) < 15.0);
}

float LoadHudTile(int slot) {
    uint cols, rows;
    hudBindings.GetDimensions(cols, rows);
    if (cols != 17 || rows != 1 || slot < 0 || slot >= 17) return -1.0;
    float tile = round(hudBindings.Load(int3(slot, 0, 0)) * 255.0) - 1.0;
    return (tile >= 0.0 && tile < 155.0) ? tile : -1.0;
}

bool DrawHudTile(out float4 color, Texture2D<float4> src, SamplerState smp,
                 float tile, float2 local, float2 position, float mode) {
    float2 cell = float2(fmod(tile, 16.0), floor(tile / 16.0));
    float2 clamped = clamp(local, 0.0, 1.0);
    return DrawEditorIcon(color, src, smp, 8.0 + 2.0 * cell + clamped, position, mode);
}

float4 SampleHudAtlas(SamplerState smp, float tile, float2 local) {
    float2 cell = float2(fmod(tile, 16.0), floor(tile / 16.0));
    float2 pixel = cell * 48.0 + clamp(local * 48.0, 0.5, 47.5);
    return editorAtlas.SampleLevel(smp, pixel / float2(768.0, 480.0), 0);
}

// Uniform-only 48x48 menu sprite matcher (LB/RB/LT/RT, KajiTop/TeaTop Y, and
// NPC dialogue advance A/B in KajiTalkTop/TeaTalkTop).
// Midpoint (140,142,140) on RB(30,22) matches both BC3 (k=3) and BGRA (k=0, ent=1510).
int MatchUniformMenu48Slot(Texture2D<float4> src) {
    if (NearRGB(src, int2(13, 25), float3(153, 150, 153)) &&
        NearRGB(src, int2(18, 24), float3(38, 36, 38)) &&
        NearRGB(src, int2(29, 23), float3(198, 203, 198)) &&
        NearRGB(src, int2(33, 23), float3(153, 154, 153))) return 8;
    if (NearRGB(src, int2(12, 23), float3(123, 123, 123)) &&
        NearRGB(src, int2(21, 22), float3(206, 207, 206)) &&
        NearRGB(src, int2(30, 22), float3(140, 142, 140)) &&
        NearRGB(src, int2(42, 23), float3(24, 24, 24))) return 9;
    if (NearRGB(src, int2(14, 24), float3(148, 147, 148)) &&
        NearRGB(src, int2(19, 22), float3(41, 40, 41)) &&
        NearRGB(src, int2(27, 22), float3(198, 195, 198)) &&
        NearRGB(src, int2(34, 16), float3(93, 95, 93))) return 10;
    if (NearRGB(src, int2(12, 20), float3(66, 60, 66)) &&
        NearRGB(src, int2(28, 19), float3(74, 73, 74)) &&
        NearRGB(src, int2(35, 16), float3(206, 207, 206)) &&
        NearRGB(src, int2(20, 17), float3(206, 203, 206))) return 11;
    if (NearRGB(src, int2(18, 17), float3(239, 223, 107)) &&
        NearRGB(src, int2(24, 24), float3(231, 219, 107)) &&
        NearRGB(src, int2(29, 17), float3(231, 219, 107)) &&
        NearRGB(src, int2(24, 32), float3(214, 199, 99))) return 15;
    if (NearRGB(src, int2(24, 17), float3(107, 203, 107)) &&
        NearRGB(src, int2(17, 30), float3(107, 199, 107)) &&
        NearRGB(src, int2(30, 31), float3(107, 199, 107)) &&
        NearRGB(src, int2(24, 23), float3(8, 8, 8))) return 16;
    if (NearRGB(src, int2(18, 17), float3(145, 52, 57)) &&
        NearRGB(src, int2(31, 26), float3(93, 37, 40)) &&
        NearRGB(src, int2(19, 32), float3(231, 81, 90)) &&
        NearRGB(src, int2(28, 18), float3(222, 77, 90))) return 16;
    return -1;
}

bool DrawHud(out float4 color, Texture2D<float4> src, SamplerState smp,
             float2 uv, float2 position, float mode) {
    if (DrawEditorIcon(color, src, smp, uv, position, mode)) return true;
    uint w, h;
    src.GetDimensions(w, h);
    if (w != h) return false;
    int slot = -1;
    float2 local = uv;
    if (w == 68) {
        // Loading screen and dialogue advance 68x68 button (ent=213[1] green A,
        // ent=213[0] red B when confirm=B; distinct from in-world B at (33,23)).
        bool decideA = NearRGB(src, int2(33, 23), float3(107, 207, 107)) &&
                       NearRGB(src, int2(26, 41), float3(107, 199, 107)) &&
                       NearRGB(src, int2(41, 41), float3(107, 203, 107)) &&
                       NearRGB(src, int2(34, 31), float3(0, 4, 0));
        bool decideB = NearRGB(src, int2(28, 24), float3(230, 80, 90)) &&
                       NearRGB(src, int2(28, 43), float3(230, 80, 90)) &&
                       NearRGB(src, int2(42, 39), float3(222, 76, 90)) &&
                       NearRGB(src, int2(33, 23), float3(90, 28, 32));
        if (!decideA && !decideB) return false;
        float tile = LoadHudTile(12);
        if (tile < 0.0) return false;
        local = (uv * 68.0 - 34.0) / 48.0 + 0.5;
        if (any(local < 0.0) || any(local > 1.0)) {
            color = float4(0, 0, 0, 0);
            return true;
        }
        return DrawHudTile(color, src, smp, tile, local, position, mode);
    } else if (w == 48) {
        // Restrict literal X/Y footer sprite fallback to the 1080p menu footer;
        // outside the footer, Y maps to slot 15 (KajiTop/TeaTop only).
        if (position.y >= 971 && position.y < 1021) {
            if (NearRGB(src, int2(18, 17), float3(99, 170, 222)) &&
                NearRGB(src, int2(18, 32), float3(99, 174, 222)) &&
                NearRGB(src, int2(29, 32), float3(99, 174, 231)) &&
                NearRGB(src, int2(29, 17), float3(99, 174, 222))) slot = 6;
            else if (NearRGB(src, int2(18, 17), float3(239, 223, 107)) &&
                     NearRGB(src, int2(24, 24), float3(231, 219, 107)) &&
                     NearRGB(src, int2(29, 17), float3(231, 219, 107)) &&
                     NearRGB(src, int2(24, 32), float3(214, 199, 99))) slot = 7;
        }
        if (slot < 0) {
            slot = MatchUniformMenu48Slot(src);
            if (slot < 0) return false;
        }
    } else if (w == 120) {
        bool stance = NearRGB(src, int2(26, 59), float3(132, 182, 222)) &&
                      NearRGB(src, int2(59, 21), float3(231, 215, 115)) &&
                      NearRGB(src, int2(94, 58), float3(222, 117, 123)) &&
                      NearRGB(src, int2(60, 98), float3(165, 215, 165));
        bool ammo = NearRGB(src, int2(21, 53), float3(132, 178, 214)) &&
                    NearRGB(src, int2(30, 66), float3(132, 178, 214)) &&
                    NearRGB(src, int2(55, 16), float3(222, 211, 107)) &&
                    NearRGB(src, int2(60, 28), float3(222, 207, 107));
        if (!stance && !ammo) return false;
        float2 p = uv * 120.0 - 60.0;
        float2 center;
        if (abs(p.x) > abs(p.y)) {
            if (p.x > 0 && !stance) return false;
            center = float2(p.x > 0 ? 34.0 : -34.0, 0.0);
            slot = stance ? (p.x > 0 ? 5 : 2) : 0;
        } else {
            if (p.y > 0 && !stance) return false;
            center = float2(0.0, p.y > 0 ? 36.0 : -36.0);
            slot = stance ? (p.y > 0 ? 4 : 3) : 1;
        }
        local = (p - center) / 36.0 + 0.5;
        if (any(local < 0.0) || any(local > 1.0)) return false;
    } else {
        return false;
    }
    float tile = LoadHudTile(slot);
    if (tile < 0.0) return false;
    return DrawHudTile(color, src, smp, tile, local, position, mode);
}

// All conditions affecting the return value MUST remain uniform across pixels so
// d3dcompiler_46 never places the original shader's Sample() calls inside
// varying flow control (error X8000 / warning X4121).
bool DrawHud5050(out float4 color, Texture2D<float4> src, SamplerState smp,
                 float2 uv, float2 position, float mode) {
    color = float4(0, 0, 0, 0);
    uint aw, ah;
    editorAtlas.GetDimensions(aw, ah);
    if (aw != 768 || ah != 480) return false;

    bool matched = false;
    uint w, h;
    src.GetDimensions(w, h);
    if (w == 68 && h == 68) {
        // In-world interact 68x68 red B (ent=60[45], ent=62[17], ent=63[1], ent=64[1]).
        if (NearRGB(src, int2(28, 24), float3(231, 80, 91)) &&
            NearRGB(src, int2(28, 43), float3(231, 80, 91)) &&
            NearRGB(src, int2(40, 28), float3(227, 78, 90)) &&
            NearRGB(src, int2(33, 23), float3(0, 0, 0))) {
            float tile = LoadHudTile(13);
            if (tile >= 0.0) {
                matched = true;
                float2 local = (uv * 68.0 - 34.0) / 48.0 + 0.5;
                if (all(local >= 0.0) && all(local <= 1.0)) {
                    color = SampleHudAtlas(smp, tile, local);
                }
            }
        }
    } else if (w == 48 && h == 48) {
        // In-world interact small 48x48 red B (ent=60[47], ent=63[2], ent=64[2]),
        // plus uniform 48x48 menu sprites (LB/RB/LT/RT, KajiTop/TeaTop Y, and
        // KajiTalkTop/TeaTalkTop A/B) if drawn through the 2-stage UI blend shader.
        int slot = -1;
        if (NearRGB(src, int2(17, 14), float3(231, 80, 91)) &&
            NearRGB(src, int2(17, 33), float3(231, 80, 91)) &&
            NearRGB(src, int2(31, 29), float3(173, 60, 68)) &&
            NearRGB(src, int2(30, 18), float3(77, 27, 30))) {
            slot = 13;
        } else {
            slot = MatchUniformMenu48Slot(src);
        }
        if (slot >= 0) {
            float tile = LoadHudTile(slot);
            if (tile >= 0.0) {
                matched = true;
                color = SampleHudAtlas(smp, tile, uv);
            }
        }
    } else if (w == 700 && h == 108) {
        // Storehouse / Item Box switch banner (ent=603[0] icon_bace_kyoten):
        // return true uniformly for the entire texture, keeping original pixels
        // outside [36..90, 26..80] and compositing the replacement icon inside.
        if (NearRGB(src, int2(54, 60), float3(247, 251, 247)) &&
            NearRGB(src, int2(54, 48), float3(255, 255, 255)) &&
            NearRGB(src, int2(74, 59), float3(247, 247, 247)) &&
            NearRGB(src, int2(74, 48), float3(255, 251, 255)) &&
            NearRGB(src, int2(65, 53), float3(255, 251, 255)) &&
            NearRGB(src, int2(61, 58), float3(82, 80, 82))) {
            float tile = LoadHudTile(14);
            if (tile >= 0.0) {
                matched = true;
                float2 p = uv * float2(700.0, 108.0);
                if (p.x >= 36.0 && p.x <= 90.0 && p.y >= 26.0 && p.y <= 80.0) {
                    float4 bg = src.SampleLevel(smp, float2(100.0 / 700.0, uv.y), 0);
                    float2 local = (p - float2(63.0, 53.0)) / 48.0 + 0.5;
                    if (any(local < 0.0) || any(local > 1.0)) {
                        color = bg;
                    } else {
                        float4 icon = SampleHudAtlas(smp, tile, local);
                        color.rgb = lerp(bg.rgb, icon.rgb, icon.a);
                        color.a = saturate(icon.a + bg.a * (1.0 - icon.a));
                    }
                } else {
                    color = src.SampleLevel(smp, uv, 0);
                }
            }
        }
    }
    return matched;
}
