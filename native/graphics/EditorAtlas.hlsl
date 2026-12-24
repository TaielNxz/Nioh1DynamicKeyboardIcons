// Only the private editor callback emits these spaced UV rectangles.
// Standard controller prompts continue through the original pixel shader.
Texture2D<float4> editorAtlas : register(t69);

bool DrawEditorIcon(out float4 color, Texture2D<float4> original, SamplerState samplerState,
                    float2 uv, float2 position, float mode) {
    color = 0;
    if (any(uv < 8.0) || any(uv > float2(39.0, 27.0))) return false;
    float2 cell = floor((uv - 8.0) * 0.5);
    float2 local = uv - (8.0 + cell * 2.0);
    if (any(local > 1.0) || cell.y * 16 + cell.x >= 155) return false;
    uint width, height;
    editorAtlas.GetDimensions(width, height);
    if (width != 768 || height != 480) return false;
    float2 pixel = cell * 48.0 + clamp(local * 48.0, 0.5, 47.5);
    color = editorAtlas.SampleLevel(samplerState, pixel / float2(768, 480), 0);
    return true;
}
