layout(location = 0) in vec4 iPos;     // xyz position, w size
layout(location = 1) in vec4 iColor;   // rgb colour, a how thick
layout(location = 2) in float iTurn;
out vec2 vUV;
flat out vec4 vColor;
flat out float vTurn;
void main() {
    vec2 q = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2.0 - 1.0;
    vec3 right = normalize(cross(F.camFwd.xyz, vec3(0, 1, 0))), up = cross(right, F.camFwd.xyz);
    float c = cos(iTurn), s = sin(iTurn);
    vec2 r = vec2(q.x * c - q.y * s, q.x * s + q.y * c) * iPos.w * 0.5;
    vUV = q; vTurn = iTurn;
    vec3 sky = F.sh[0].rgb * 0.282095 / PI, sun = F.sunColor.rgb * max(F.sun.y, 0.0) * 0.22;
    // Thins out when it is right in front of the eyes.
    vColor = vec4(iColor.rgb * (sky + sun), iColor.a * smoothstep(0.3, 1.6, distance(iPos.xyz, F.cam.xyz)) * (1.0 - fogOver(iPos.xyz - F.cam.xyz)));
    gl_Position = F.viewProj * vec4(iPos.xyz + right * r.x + up * r.y, 1.0);
}
