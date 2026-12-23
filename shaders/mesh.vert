#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNrm;
layout(location = 0) out vec3 vWorld;
layout(location = 1) out vec3 vNormal;
layout(location = 2) out vec3 vLocal;
layout(location = 3) out vec3 vLocalN;
layout(location = 4) flat out int vId;
invariant gl_Position;
void main() {
    Instance I = inst[gl_InstanceIndex];
    vec3 p, n;
    if (I.pos.w > 0.0) {                       // rounded box: corners keep their size at any scale
        p = sign(aPos) * (I.size.xyz * 0.5 - I.pos.w) + aNrm * I.pos.w;
        n = aNrm;
    } else {
        p = aPos * I.size.xyz;
        n = normalize(aNrm / I.size.xyz);
    }
    vLocal = p; vLocalN = n; vId = gl_InstanceIndex;
    vWorld = rotate(I.rot, p) + I.pos.xyz;
    vNormal = rotate(I.rot, n);
    gl_Position = (P.i.x >= 0 ? F.shadow[P.i.x] : F.viewProj) * vec4(vWorld, 1.0);
}
