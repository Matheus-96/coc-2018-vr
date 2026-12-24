// One triangle that covers the image of an eye, black where the view is far from
// what is straight ahead.

cbuffer Eye : register(b0) {
    float2 top_left, bottom_right; // tangents of the angles, see EyeEdges
    float clear, dark; // from straight ahead, in radians
    float strength;
};

struct Corner {
    float4 position : SV_Position;
    float2 aside : ASIDE;
};

Corner cover(uint id : SV_VertexID) {
    const float2 corner = float2((id << 1) & 2, id & 2);
    Corner result;
    result.position = float4(corner * float2(2, -2) + float2(-1, 1), 0, 1);
    result.aside = lerp(top_left, bottom_right, corner);
    return result;
}

float4 darken(Corner corner) : SV_Target {
    return float4(0, 0, 0, strength * smoothstep(clear, dark, atan(length(corner.aside))));
}
