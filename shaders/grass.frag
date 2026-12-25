in vec3 vWorld;
in vec3 vNormal;
in vec3 vColor;
in float vUp;
out vec4 oColor;
//LIGHT
void main() {
    vec3 N = normalize(vNormal), V = normalize(F.cam.xyz - vWorld), L = F.sun.xyz;
    vec3 albedo = vColor * mix(0.85, 1.55, vUp) * (1.0 - 0.45 * F.air.y);
    vec3 sun = F.sunColor.rgb * sunShadow(vWorld, vec3(0, 1, 0), 0.7);
    vec3 c = albedo / PI * sun * max(dot(N, L), 0.0);
    c += albedo * vec3(1.2, 1.2, 0.4) / PI * sun * pow(clamp(dot(-V, L), 0.0, 1.0), 4.0) * vUp;
    c += sun * 0.02 * pow(clamp(dot(N, normalize(L + V)), 0.0, 1.0), 20.0) * vUp;
    c += albedo * (skyLight(N) / PI + vec3(0.7, 0.8, 1.0) * F.weather.x) * mix(0.6, 1.1, vUp);
    oColor = vec4(hazed(c, vWorld), 1.0);
}
