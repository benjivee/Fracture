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
void main() {
    vec3 p, n;
    if (iPos.w > 0.0) {                       // rounded box: corners keep their size at any scale
        p = sign(aPos) * (iSize.xyz * 0.5 - iPos.w) + aNrm * iPos.w;
        n = aNrm;
    } else {
        p = aPos * iSize.xyz;
        n = normalize(aNrm / iSize.xyz);
    }
    vFoam = abs(iSize.w - 22.0) < 0.5 ? clamp(length(aNrm / iSize.xyz) - 1.0, 0.0, 1.0) : 0.0;     // running water: how white it is
    vLocal = p; vLocalN = n; vRound = iPos.w;
    vRot = iRot; vSize = iSize; vTint = iTint; vMisc = iMisc;
    vWorld = rotate(iRot, p) + iPos.xyz;
    vNormal = rotate(iRot, n);
    gl_Position = (Pi.x >= 0 ? F.shadow[Pi.x] : F.viewProj) * vec4(vWorld, 1.0);
}
