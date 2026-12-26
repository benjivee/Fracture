layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNrm;
layout(location = 2) in vec4 iRot;    // quaternion
layout(location = 3) in vec4 iPos;    // xyz position, w rounded edge size
layout(location = 4) in vec4 iSize;   // xyz full size, w texture layer
layout(location = 5) in vec4 iTint;   // rgb tint, w metallic
layout(location = 6) in vec4 iMisc;   // x roughness scale, y texture offset, z glow, w damage
out vec3 vWorld;
out vec3 vNormal;
out vec3 vLocal;
out vec3 vLocalN;
flat out vec4 vRot, vSize, vTint, vMisc;
flat out float vRound;
out float vFoam;
invariant gl_Position;                // some chips would else work it out a little differently in every pass
void main() {
    vec3 p, n;
    if (iPos.w > 0.0) {                       // rounded box: corners keep their size at any scale
        p = sign(aPos) * (iSize.xyz * 0.5 - iPos.w) + aNrm * iPos.w;
        n = aNrm;
    } else {
        p = aPos * iSize.xyz;
        n = normalize(aNrm / iSize.xyz);
    }
    float rough = iMisc.x;
    if (rough > 131071.5) {                   // a wedge of a round floor: wider at one end than at the other
        float more = (float(int(rough) & 255) - 128.0) / 127.0;
        p.x *= 1.0 - more * 2.0 * p.z / iSize.z;
        n = normalize(n + vec3(0.0, 0.0, abs(n.x) * more * iSize.x / iSize.z));
        rough = 1.0;
    }
    else if (rough > 65535.5) {                    // a box that is narrower at the top: the word says by how many sixteenths on each side
        ivec4 k = (ivec4(int(rough)) >> ivec4(0, 4, 8, 12)) & 15;
        vec4 inset = vec4(k) / 16.0 * iSize.xxzz;
        float h = p.y / iSize.y + 0.5;
        vec2 share = p.xz / iSize.xz + 0.5;
        p.xz = mix(-0.5 * iSize.xz + inset.xz * h, 0.5 * iSize.xz - inset.yw * h, share);
        n = normalize(n + vec3(0.0, (abs(n.x) * (n.x < 0.0 ? inset.x : inset.y) + abs(n.z) * (n.z < 0.0 ? inset.z : inset.w)) / iSize.y, 0.0));
        rough = 1.0;
    }
    vFoam = abs(iSize.w - 22.0) < 0.5 ? clamp(length(aNrm / iSize.xyz) - 1.0, 0.0, 1.0) : 0.0;     // running water: how white it is
    vLocal = p; vLocalN = n; vRound = iPos.w;
    vRot = iRot; vSize = iSize; vTint = iTint; vMisc = vec4(rough, iMisc.yzw);
    vWorld = rotate(iRot, p) + iPos.xyz;
    vNormal = rotate(iRot, n);
    gl_Position = (Pi.x >= 0 ? F.shadow[Pi.x] : F.viewProj) * vec4(vWorld, 1.0);
}
