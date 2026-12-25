// Crowns of trees: sheets with leaves on them. The four corners of each come in a fixed order.
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNrm;    // points out of the crown; its length says how much light gets there
layout(location = 2) in vec4 iRot;
layout(location = 3) in vec4 iPos;
layout(location = 4) in vec4 iSize;   // w which plant
layout(location = 5) in vec4 iTint;
layout(location = 6) in vec4 iMisc;
out vec3 vWorld;
out vec3 vOut;
out vec2 vUV;
out float vOpen;
flat out vec4 vTint;
flat out float vLayer;
void main() {
    vLayer = iSize.w < 24.5 ? 18.0 : iSize.w < 25.5 ? 19.0 : 20.0;
    int k = gl_VertexID % 4;
    vUV = vLayer > 19.5 ? vec2(0.5 + aPos.x * 0.53, clamp(aPos.z + 0.5, 0.004, 0.996)) : vec2(k == 1 || k == 2 ? 1.0 : 0.0, k > 1 ? 1.0 : 0.0);
    vOpen = length(aNrm);
    vOut = normalize(rotate(iRot, aNrm / iSize.xyz));
    vWorld = rotate(iRot, aPos * iSize.xyz) + iPos.xyz;
    vTint = vec4(iTint.rgb, iMisc.z);
    float t = F.opts.z, gust = 0.4 + 0.6 * vnoise(vWorld.xz * 0.07 - F.opts.z * 0.35);
    vec3 way = vec3(sin(t * 1.7 + vWorld.x * 0.8 + vWorld.y), 0.35 * sin(t * 2.3 + vWorld.z * 1.3), cos(t * 1.4 + vWorld.z * 0.9));
    vWorld += way * (0.010 + 0.075 * F.fall.w) * gust * vOpen * min(1.0, length(iSize.xyz) * 0.4);
    gl_Position = (Pi.x >= 0 ? F.shadow[Pi.x] : F.viewProj) * vec4(vWorld, 1.0);
}
