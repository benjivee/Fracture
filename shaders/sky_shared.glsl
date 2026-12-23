// Atmosphere model. This file is compiled twice: as GLSL for the sky image, and as C++ for the
// sun colour and ambient light, so both always agree. Units are kilometres.
const float kEarth = 6371.0f;
const float kTop = 6451.0f;

float farHit(vec3 o, vec3 d, float r) {
    float b = dot(o, d), c = dot(o, o) - r * r, q = b * b - c;
    return q < 0.0f ? -1.0f : -b + sqrt(q);
}
float nearHit(vec3 o, vec3 d, float r) {
    float b = dot(o, d), c = dot(o, o) - r * r, q = b * b - c;
    return q < 0.0f ? -1.0f : -b - sqrt(q);
}
vec3 airDensity(float h) { // molecules, haze, ozone
    return vec3(exp(-h / 8.0f), exp(-h / 1.2f), max(0.0f, 1.0f - abs(h - 25.0f) / 15.0f));
}
vec3 extinction(vec3 d) {
    return vec3(5.802e-3f, 13.558e-3f, 33.1e-3f) * d.x + vec3(9.5e-3f) * d.y + vec3(0.65e-3f, 1.881e-3f, 0.085e-3f) * d.z;
}
vec3 sunlightAt(vec3 p, vec3 sun) {
    float up = dot(p, sun) / length(p);
    float shade = clamp((up + 0.03f) / 0.05f, 0.0f, 1.0f); // soft edge of the planet's shadow
    if (shade <= 0.0f) return vec3(0.0f);
    float t = farHit(p, sun, kTop) / 8.0f;
    vec3 sum = vec3(0.0f);
    for (int i = 0; i < 8; ++i) {
        vec3 q = p + sun * (t * (float(i) + 0.5f));
        sum += airDensity(max(0.0f, length(q) - kEarth)) * t;
    }
    return exp(-extinction(sum)) * shade;
}
vec3 skyRadiance(vec3 dir, vec3 sun) {
    vec3 o = vec3(0.0f, kEarth + 0.05f, 0.0f);
    float ground = nearHit(o, dir, kEarth);
    bool hitsGround = ground > 0.0f;
    float end = hitsGround ? ground : farHit(o, dir, kTop);
    float mu = dot(dir, sun);
    float rayleigh = 0.0596831f * (1.0f + mu * mu);
    float g = 0.76f;
    float mie = 0.1193662f * (1.0f - g * g) * (1.0f + mu * mu) / ((2.0f + g * g) * pow(1.0f + g * g - 2.0f * g * mu, 1.5f));
    vec3 light = vec3(0.0f), through = vec3(1.0f);
    float before = 0.0f;
    for (int i = 0; i < 24; ++i) {
        float s = (float(i) + 1.0f) / 24.0f;
        float t = end * s * s;
        float dt = t - before;
        vec3 p = o + dir * (before + dt * 0.5f);
        before = t;
        vec3 d = airDensity(max(0.0f, length(p) - kEarth));
        vec3 step = exp(-extinction(d) * dt);
        vec3 sunHere = sunlightAt(p, sun);
        vec3 sr = vec3(5.802e-3f, 13.558e-3f, 33.1e-3f) * d.x;
        vec3 sm = vec3(8.5e-3f) * d.y;
        // The last term stands in for light that scatters more than once.
        vec3 s1 = (sr * rayleigh + sm * mie) * sunHere + (sr + sm) * sunHere * 0.045f;
        light += through * s1 * dt;
        through *= step;
    }
    if (hitsGround) light += through * vec3(0.16f, 0.145f, 0.12f) * 0.3183f * sunlightAt(o, sun) * max(0.0f, sun.y);
    return light;
}
