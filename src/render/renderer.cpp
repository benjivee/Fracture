#include "render/renderer.h"
#include "physics/climate.h"
#include "materials/materials.h"
#include "render/cells.h"
#include "shaders.h"
#include <GLES2/gl2ext.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <emscripten/html5.h>
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <stdexcept>

namespace fr {
namespace atmosphere {
using namespace glm;
#include "../../shaders/sky_shared.glsl"
} // namespace atmosphere

namespace {
constexpr float kNear = 0.06f, kFar = 600.0f;
struct GpuInstance { glm::vec4 rot, pos, size, tint, misc; };
struct GpuFrame {
    glm::mat4 viewProj, invViewProj, shadow[5];
    glm::vec4 splits, texel, cam, camFwd, sun, sunColor, screen, opts, sh[9], cloud, air, weather, wind, fall;
};
// Every texture keeps its own slot, so passes never have to bind anything twice.
enum Slot { Shadow, Albedo, Detail, Sky, Depth, Normal, Ao, Hdr, Bloom, Cloud, Noise, Src, Scratch, Land, Field, Dug };
constexpr const char* kSlots[] = {"shadowMap", "albedoTex", "detailTex", "skyTex", "depthTex", "normalTex", "aoTex", "hdrTex", "bloomTex", "cloudTex", "noiseTex", "srcTex", "scratchTex", "landTex", "fieldTex", "dugTex"};
void bind(Slot s, GLenum kind, GLuint tex) { glActiveTexture(GL_TEXTURE0 + static_cast<GLenum>(s)); glBindTexture(kind, tex); }
void filter(GLenum kind, GLenum small, GLenum big, GLenum wrap) {
    glTexParameteri(kind, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(small));
    glTexParameteri(kind, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(big));
    glTexParameteri(kind, GL_TEXTURE_WRAP_S, static_cast<GLint>(wrap));
    glTexParameteri(kind, GL_TEXTURE_WRAP_T, static_cast<GLint>(wrap));
}
} // namespace

GLuint Renderer::program(const char* vert, const char* frag, const std::string& defines) {
    const std::string head = "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\nprecision highp sampler2DArray;\nprecision highp sampler2DArrayShadow;\n" + defines;
    const bool plain = frag == glsl_materials_frag;           // has its own small helpers
    std::string f = frag;
    if (const size_t at = f.find("//SKY_SHARED"); at != std::string::npos) f.replace(at, 12, glsl_sky_shared_glsl);
    if (const size_t at = f.find("//LIGHT"); at != std::string::npos) f.replace(at, 7, glsl_light_glsl);
    const GLuint p = glCreateProgram();
    for (int k = 0; k < 2; ++k) {
        const std::string src = head + (k && plain ? "" : glsl_common_glsl) + (k ? f : std::string(vert));
        const GLuint s = glCreateShader(k ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER);
        const char* c = src.c_str();
        glShaderSource(s, 1, &c, nullptr);
        glCompileShader(s);
        GLint ok = 0;
        glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char log[1000] = "";
            glGetShaderInfoLog(s, sizeof log, nullptr, log);
            throw std::runtime_error(std::string("A shader did not compile: ") + log);
        }
        glAttachShader(p, s);
        glDeleteShader(s);
    }
    glLinkProgram(p);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1000] = "";
        glGetProgramInfoLog(p, sizeof log, nullptr, log);
        throw std::runtime_error(std::string("A shader did not link: ") + log);
    }
    if (const GLuint b = glGetUniformBlockIndex(p, "Frame"); b != GL_INVALID_INDEX) glUniformBlockBinding(p, b, 0);
    glUseProgram(p);
    for (int i = 0; i < 16; ++i) if (const GLint l = glGetUniformLocation(p, kSlots[i]); l >= 0) glUniform1i(l, i);
    return p;
}

Renderer::Target Renderer::target(int w, int h, GLenum internal, int mips) {
    Target t{0, 0, w, h};
    glGenTextures(1, &t.tex);
    bind(Scratch, GL_TEXTURE_2D, t.tex);
    glTexStorage2D(GL_TEXTURE_2D, mips, internal, w, h);
    filter(GL_TEXTURE_2D, mips > 1 ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR, GL_LINEAR, GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1, &t.fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, t.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.tex, 0);
    return t;
}
void Renderer::drop(Target& t) {
    if (t.tex) glDeleteTextures(1, &t.tex);
    if (t.fbo) glDeleteFramebuffers(1, &t.fbo);
    t = {};
}

Renderer::Renderer(const GraphicsSettings& s) : set_(s) {
    const auto ctx = emscripten_webgl_get_current_context();
    if (!emscripten_webgl_enable_extension(ctx, "EXT_color_buffer_float")) {
        if (!emscripten_webgl_enable_extension(ctx, "EXT_color_buffer_half_float")) throw std::runtime_error("This graphics chip cannot draw the game's light range.");
        hdrFormat_ = GL_RGBA16F;
    }
    if (emscripten_webgl_enable_extension(ctx, "WEBGL_debug_renderer_info")) { const auto* n = reinterpret_cast<const char*>(glGetString(0x9246)); gpu_ = n ? n : ""; }
    if (gpu_.empty()) gpu_ = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    GLint n = 0;
    glGetInternalformativ(GL_RENDERBUFFER, hdrFormat_, GL_SAMPLES, 1, &n);
    maxMsaa_ = n >= 4 ? 4 : n >= 2 ? 2 : 1;

    const MeshData m = buildMeshes();
    ranges_ = m.ranges;
    glGenVertexArrays(1, &emptyVao_);
    glGenVertexArrays(1, &meshVao_);
    glBindVertexArray(meshVao_);
    glGenBuffers(1, &vertices_);
    glBindBuffer(GL_ARRAY_BUFFER, vertices_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(m.vertices.size() * sizeof(Vertex)), m.vertices.data(), GL_STATIC_DRAW);
    for (GLuint a = 0; a < 2; ++a) {
        glEnableVertexAttribArray(a);
        glVertexAttribPointer(a, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(a * sizeof(glm::vec3)));
    }
    // Index numbers are made absolute here, because WebGL has no starting vertex.
    std::vector<uint32_t> ix = m.indices;
    for (const MeshRange& r : ranges_) for (uint32_t i = 0; i < r.indexCount; ++i) ix[r.firstIndex + i] += static_cast<uint32_t>(r.vertexOffset);
    glGenBuffers(1, &indices_);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indices_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(ix.size() * 4), ix.data(), GL_STATIC_DRAW);
    glGenBuffers(1, &instances_);
    glBindBuffer(GL_ARRAY_BUFFER, instances_);
    for (GLuint a = 2; a < 7; ++a) { glEnableVertexAttribArray(a); glVertexAttribDivisor(a, 1); }
    glBindVertexArray(0);
    glGenVertexArrays(1, &dustVao_);
    glBindVertexArray(dustVao_);
    glGenBuffers(1, &dustData_);
    glBindBuffer(GL_ARRAY_BUFFER, dustData_);
    const GLint parts[3] = {4, 4, 1};
    for (GLuint a = 0, at = 0; a < 3; at += static_cast<GLuint>(parts[a]) * 4, ++a) {
        glEnableVertexAttribArray(a);
        glVertexAttribPointer(a, parts[a], GL_FLOAT, GL_FALSE, sizeof(Dust), reinterpret_cast<void*>(at));
        glVertexAttribDivisor(a, 1);
    }
    glBindVertexArray(0);
    const auto ground = climate::picture();
    glGenTextures(1, &land_);
    bind(Land, GL_TEXTURE_2D, land_);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, climate::kPoints.x, climate::kPoints.y);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, climate::kPoints.x, climate::kPoints.y, GL_RGBA, GL_UNSIGNED_BYTE, ground.data());
    filter(GL_TEXTURE_2D, GL_LINEAR, GL_LINEAR, GL_CLAMP_TO_EDGE);
    glGenTextures(1, &field_);
    const float nothing[2] = {-9, 0};
    bind(Field, GL_TEXTURE_2D, field_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RG16F, 1, 1, 0, GL_RG, GL_FLOAT, nothing);
    filter(GL_TEXTURE_2D, GL_LINEAR, GL_LINEAR, GL_CLAMP_TO_EDGE);
    glGenTextures(1, &dug_);
    bind(Dug, GL_TEXTURE_2D, dug_);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_R8, dig::kPicture.x, dig::kPicture.y);     // starts out as zeros
    filter(GL_TEXTURE_2D, GL_LINEAR, GL_LINEAR, GL_CLAMP_TO_EDGE);
    glGenBuffers(1, &uniforms_);
    glBindBuffer(GL_UNIFORM_BUFFER, uniforms_);
    glBufferData(GL_UNIFORM_BUFFER, sizeof(GpuFrame), nullptr, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_UNIFORM_BUFFER, 0, uniforms_);
    glGenFramebuffers(1, &materialFbo_);
    for (GLuint* t : {&albedo_, &detail_}) {
        glGenTextures(1, t);
        bind(t == &albedo_ ? Albedo : Detail, GL_TEXTURE_2D_ARRAY, *t);
        glTexStorage3D(GL_TEXTURE_2D_ARRAY, 10, GL_RGBA8, kTexture, kTexture, kSurfaces);
        filter(GL_TEXTURE_2D_ARRAY, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR, GL_REPEAT);
        if (emscripten_webgl_enable_extension(ctx, "EXT_texture_filter_anisotropic")) glTexParameterf(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAX_ANISOTROPY_EXT, 4);
    }
}

// Start-up is cut into short steps, so the page can show progress and the chip never stalls for long.
float Renderer::prepare() {
    constexpr int total = kSurfaces + 5;
    const char *quad = glsl_fullscreen_vert, *mesh = glsl_mesh_vert;
    if (step_ < kSurfaces) {
        if (step_ == 0) pMaterials_ = program(quad, glsl_materials_frag);
        glBindFramebuffer(GL_FRAMEBUFFER, materialFbo_);
        glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, albedo_, 0, step_);
        glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, detail_, 0, step_);
        const GLenum both[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
        glDrawBuffers(2, both);
        glDisable(GL_DEPTH_TEST);
        pass(pMaterials_, materialFbo_, kTexture, kTexture, {step_, kTexture, 0, 0});
    } else if (step_ == kSurfaces) {
        for (Slot s : {Albedo, Detail}) { glActiveTexture(GL_TEXTURE0 + static_cast<GLenum>(s)); glGenerateMipmap(GL_TEXTURE_2D_ARRAY); }
        Target n = target(256, 256, GL_R8, 9);
        const GLuint p = program(quad, glsl_noise_frag);
        pass(p, n.fbo, 256, 256);
        glDeleteProgram(p);
        noise_ = n.tex;
        bind(Noise, GL_TEXTURE_2D, noise_);
        filter(GL_TEXTURE_2D, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR, GL_REPEAT);
        glGenerateMipmap(GL_TEXTURE_2D);
    } else if (step_ == kSurfaces + 1) {
        pSkyLut_ = program(quad, glsl_skylut_frag);
        pSkyBake_ = program(quad, glsl_skybake_frag);
        pSky_ = program(quad, glsl_sky_frag);
        sky_ = target(256, 128, GL_RGBA16F, 8);
        cloud_ = target(2048, 1024, hdrFormat_);
        bind(Sky, GL_TEXTURE_2D, sky_.tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        bind(Cloud, GL_TEXTURE_2D, cloud_.tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    } else if (step_ == kSurfaces + 2) {
        pForward_[0] = program(mesh, glsl_forward_frag, "#define LOW\n#define SHADOW_TAPS 5\n");
    } else if (step_ == kSurfaces + 3) {
        pForward_[1] = program(mesh, glsl_forward_frag, "#define SHADOW_TAPS 12\n");
        pDepth_ = program(mesh, glsl_depth_frag);
        pPrepass_ = program(mesh, glsl_prepass_frag);
        pLeaf_ = program(glsl_leaf_vert, glsl_leaf_frag, "#define SHADOW_TAPS 3\n");
        pLeafDepth_ = program(glsl_leaf_vert, glsl_leaf_depth_frag);
        pGrass_ = program(glsl_grass_vert, glsl_grass_frag, "#define SHADOW_TAPS 2\n");
    } else if (step_ == kSurfaces + 4) {
        pAo_ = program(quad, glsl_ao_frag);
        pAoBlur_ = program(quad, glsl_ao_blur_frag);
        pBloom_ = program(quad, glsl_bloom_frag);
        pFinal_ = program(quad, glsl_final_frag);
        pDust_ = program(glsl_dust_vert, glsl_dust_frag);
        pRain_ = program(glsl_rain_vert, glsl_rain_frag);
        makeShadowMap();
    } else return 1;
    ++step_;
    return static_cast<float>(step_) / (total + 1);
}

void Renderer::makeShadowMap() {
    if (shadow_) { glDeleteTextures(1, &shadow_); glDeleteFramebuffers(kMaps, shadowFbo_); }
    glGenTextures(1, &shadow_);
    bind(Shadow, GL_TEXTURE_2D_ARRAY, shadow_);
    glTexStorage3D(GL_TEXTURE_2D_ARRAY, 1, GL_DEPTH_COMPONENT24, set_.shadowSize, set_.shadowSize, kMaps);
    filter(GL_TEXTURE_2D_ARRAY, GL_LINEAR, GL_LINEAR, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    glGenFramebuffers(kMaps, shadowFbo_);
    for (int c = 0; c < kMaps; ++c) {
        glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_[c]);
        glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, shadow_, 0, c);
        const GLenum none = GL_NONE;
        glDrawBuffers(1, &none);
        glReadBuffer(GL_NONE);
    }
    frame_ = 0;
}

void Renderer::resize(int w, int h) {
    for (Target* t : {&hdr_, &aoRaw_, &ao_}) drop(*t);
    for (Target& t : bloom_) drop(t);
    bloom_.clear();
    glDeleteFramebuffers(1, &msFbo_); glDeleteFramebuffers(1, &preFbo_);
    glDeleteRenderbuffers(1, &msColor_); glDeleteRenderbuffers(1, &msDepth_); glDeleteRenderbuffers(1, &sceneDepth_);
    glDeleteTextures(1, &preDepth_); glDeleteTextures(1, &normals_);
    msFbo_ = preFbo_ = msColor_ = msDepth_ = sceneDepth_ = preDepth_ = normals_ = 0;
    width_ = w;
    height_ = h;
    rw_ = std::max(64, static_cast<int>(static_cast<float>(w) * set_.renderScale));
    rh_ = std::max(64, static_cast<int>(static_cast<float>(h) * set_.renderScale));
    hdr_ = target(rw_, rh_, hdrFormat_);
    bind(Hdr, GL_TEXTURE_2D, hdr_.tex);
    const int samples = std::min(set_.msaa, maxMsaa_);
    if (samples > 1) {
        glGenRenderbuffers(1, &msColor_);
        glBindRenderbuffer(GL_RENDERBUFFER, msColor_);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, hdrFormat_, rw_, rh_);
        glGenRenderbuffers(1, &msDepth_);
        glBindRenderbuffer(GL_RENDERBUFFER, msDepth_);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_DEPTH_COMPONENT24, rw_, rh_);
        glGenFramebuffers(1, &msFbo_);
        glBindFramebuffer(GL_FRAMEBUFFER, msFbo_);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, msColor_);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, msDepth_);
    } else {
        glGenRenderbuffers(1, &sceneDepth_);
        glBindRenderbuffer(GL_RENDERBUFFER, sceneDepth_);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, rw_, rh_);
        glBindFramebuffer(GL_FRAMEBUFFER, hdr_.fbo);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, sceneDepth_);
    }
    const int hw = std::max(32, rw_ / 2), hh = std::max(32, rh_ / 2);
    if (set_.ambientOcclusion) {                               // worked out at half size, then smoothed
        aoRaw_ = target(hw, hh, GL_R8);
        ao_ = target(hw, hh, GL_R8);
        bind(Ao, GL_TEXTURE_2D, ao_.tex);
        glGenTextures(1, &normals_);
        bind(Normal, GL_TEXTURE_2D, normals_);
        glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGB10_A2, hw, hh);
        filter(GL_TEXTURE_2D, GL_NEAREST, GL_NEAREST, GL_CLAMP_TO_EDGE);
        glGenTextures(1, &preDepth_);
        bind(Depth, GL_TEXTURE_2D, preDepth_);
        glTexStorage2D(GL_TEXTURE_2D, 1, GL_DEPTH_COMPONENT24, hw, hh);
        filter(GL_TEXTURE_2D, GL_NEAREST, GL_NEAREST, GL_CLAMP_TO_EDGE);
        glGenFramebuffers(1, &preFbo_);
        glBindFramebuffer(GL_FRAMEBUFFER, preFbo_);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, normals_, 0);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, preDepth_, 0);
    } else bind(Ao, GL_TEXTURE_2D, noise_);                    // never read, but the slot must hold something
    for (int k = 0, bw = hw, bh = hh; k < kBloom && std::min(bw, bh) > 4; ++k, bw /= 2, bh /= 2) bloom_.push_back(target(bw, bh, hdrFormat_));
    bind(Bloom, GL_TEXTURE_2D, bloom_[0].tex);
    built_ = set_;
}

void Renderer::updateSun(glm::vec3 dir) {
    if (glm::distance(dir, sunDir_) < (skyDirty_ ? 0.0f : 4e-3f)) return;        // a quarter of a degree
    sunDir_ = dir;
    skyDirty_ = true;
    sunColor_ = atmosphere::sunlightAt({0, atmosphere::kEarth + 0.05f, 0}, dir) * 20.0f;
    // Sum the sky over all directions into nine numbers that describe soft light from every side.
    for (auto& s : sh_) s = glm::vec3(0);
    constexpr int rows = 12, cols = 24;
    constexpr float pi = 3.14159265f;
    for (int j = 0; j < rows; ++j)
        for (int i = 0; i < cols; ++i) {
            const float t = pi * (static_cast<float>(j) + 0.5f) / rows, p = 2 * pi * (static_cast<float>(i) + 0.5f) / cols;
            const glm::vec3 d(std::cos(p) * std::sin(t), std::cos(t), std::sin(p) * std::sin(t));
            // The 1.25 allows for clouds, which brighten the sky as seen from the ground.
            const glm::vec3 L = (atmosphere::skyRadiance(d, dir) * 20.0f * (d.y > 0 ? 1.25f : 1.0f) + glm::vec3(0.004f, 0.006f, 0.012f)) * (std::sin(t) * pi / rows * 2 * pi / cols);
            const float y[9] = {0.282095f, 0.488603f * d.y, 0.488603f * d.z, 0.488603f * d.x, 1.092548f * d.x * d.y, 1.092548f * d.y * d.z,
                                0.315392f * (3 * d.z * d.z - 1), 1.092548f * d.x * d.z, 0.546274f * (d.x * d.x - d.y * d.y)};
            for (int k = 0; k < 9; ++k) sh_[k] += L * y[k];
        }
    const float spread[9] = {pi, 2.094395f, 2.094395f, 2.094395f, 0.785398f, 0.785398f, 0.785398f, 0.785398f, 0.785398f};
    for (int k = 0; k < 9; ++k) sh_[k] *= spread[k] * (k ? 1.0f : 1.22f);           // light that has bounced around fills the shadows
    // Like an eye adapting: brighter scenes get a shorter exposure.
    const glm::vec3 grey(0.2126f, 0.7152f, 0.0722f);
    const float up = glm::dot(sh_[0], grey) * 0.282095f + glm::dot(sunColor_, grey) * std::max(dir.y, 0.0f);
    exposure_ = 2.1f / std::pow(std::max(up / pi, 0.02f), 0.80f) * 0.50f;
}

void Renderer::pass(GLuint prog, GLuint fbo, int w, int h, glm::ivec4 p) {
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, w, h);
    glUseProgram(prog);
    if (const GLint l = glGetUniformLocation(prog, "Pi"); l >= 0) glUniform4i(l, p.x, p.y, p.z, p.w);
    glBindVertexArray(emptyVao_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

void Renderer::drawBatches(const std::vector<Batch>& bs, bool leaves) {
    for (const Batch& b : bs) {
        if (b.leaves != leaves) continue;
        for (GLuint a = 0; a < 5; ++a)
            glVertexAttribPointer(a + 2, 4, GL_FLOAT, GL_FALSE, sizeof(GpuInstance), reinterpret_cast<void*>(static_cast<size_t>(b.first) * sizeof(GpuInstance) + a * sizeof(glm::vec4)));
        const MeshRange& r = ranges_[static_cast<int>(b.mesh)];
        glDrawElementsInstanced(GL_TRIANGLES, static_cast<GLsizei>(r.indexCount), GL_UNSIGNED_INT, reinterpret_cast<void*>(static_cast<size_t>(r.firstIndex) * 4), b.count);
    }
}

void Renderer::draw(const FrameView& v, const std::vector<DrawItem>& items, const std::vector<Dust>& dust, int width, int height) {
    if (width < 8 || height < 8) return;
    if (set_.shadowSize != built_.shadowSize) makeShadowMap();
    if (width != width_ || height != height_ || set_.msaa != built_.msaa || set_.renderScale != built_.renderScale || set_.ambientOcclusion != built_.ambientOcclusion || set_.shadowSize != built_.shadowSize)
        resize(width, height);
    updateSun(v.sunDir);

    const float aspect = static_cast<float>(rw_) / static_cast<float>(rh_), focal = 1.0f / std::tan(v.fovY * 0.5f);
    glm::mat4 proj(0.0f);
    proj[0][0] = focal / aspect;
    proj[1][1] = focal;
    proj[2][2] = -(kFar + kNear) / (kFar - kNear);
    proj[2][3] = -1;
    proj[3][2] = -2 * kFar * kNear / (kFar - kNear);
    if (v.over > 0) proj = glm::ortho(-v.over * aspect, v.over * aspect, -v.over, v.over, kNear, kFar);
    // Clouds take the sunlight and give back a grey, even light from above. The sky itself is painted anew in small steps.
    const FrameView::Sky& sky = v.sky;
    const float closed = glm::smoothstep(0.25f, 0.95f, sky.cover), sunny = 1 - 0.93f * closed;
    const glm::vec3 grey(0.2126f, 0.7152f, 0.0722f), skyMean = sh_[0] * 0.282095f / 3.14159265f, sunMean = sunColor_ * std::max(v.sunDir.y, 0.0f) / 3.14159265f;
    const glm::vec3 under = glm::mix(glm::vec3(glm::dot(skyMean + sunMean, grey)), skyMean + sunMean, 0.35f) * glm::vec3(0.96f, 1.0f, 1.06f) * 0.62f * (1 - 0.62f * sky.dark);
    clouds_ = {under, closed};
    if (std::abs(sky.cover - bakedCover_) > 0.05f || std::abs(sky.dark - bakedDark_) > 0.08f || (sky.cover != bakedCover_ && sky.cover == 0)) skyDirty_ = true;
    if (skyDirty_) { bakedCover_ = sky.cover; bakedDark_ = sky.dark; }
    const float even[9] = {0.282095f * 12.5663706f, 0.488603f * 2.0f, 0, 0, 0, 0, 0, 0, 0};        // equal from all sides, and more from above
    const float spread0 = 3.14159265f, spread1 = 2.094395f, exposure = exposure_ * (1 + 0.18f * closed) * (1 - 0.38f * sky.dark);
    const glm::mat4 view = glm::mat4_cast(glm::inverse(v.camRot)) * glm::translate(glm::mat4(1), -v.camPos);
    GpuFrame g{};
    g.viewProj = proj * view;
    g.invViewProj = glm::inverse(g.viewProj);
    const glm::vec3 fwd = v.camRot * glm::vec3(0, 0, -1);
    g.cam = {v.camPos, kNear};
    g.camFwd = {fwd, kFar};
    g.sun = {v.sunDir, sky.dust};
    g.sunColor = {sunColor_ * sunny, exposure * set_.brightness};
    g.screen = {rw_, rh_, 1.0f / static_cast<float>(rw_), 1.0f / static_cast<float>(rh_)};
    g.opts = {set_.ambientOcclusion ? 1 : 0, set_.bloom, v.time, set_.shadowSize};
    for (int i = 0; i < 9; ++i) g.sh[i] = {glm::mix(sh_[i], under * even[i] * (i ? spread1 : spread0) * 0.92f, closed), 0};
    const float step = std::clamp(v.time - lastTime_, 0.0f, 0.1f);
    lastTime_ = v.time;
    const glm::vec3 drop = sky.snow > sky.rain ? glm::vec3(sky.wind.x * 0.6f, -1.6f, sky.wind.z * 0.6f) : glm::vec3(sky.wind.x * 0.55f, -11.0f, sky.wind.z * 0.55f);
    fall_ = glm::mod(fall_ + drop * step, glm::vec3(26, 16, 26));              // the size of the box in rain.vert
    g.cloud = clouds_;
    g.air = {0.045f * std::pow(sky.fog, 1.6f), sky.wet, sky.white, sky.cover};
    g.weather = {sky.flash * 1.6f / exposure, sky.rain, sky.snow, sky.dark};
    g.wind = {drop, 0};
    g.fall = {fall_, std::min(1.0f, glm::length(glm::vec2(sky.wind.x, sky.wind.z)) * 0.06f)};

    // Three shadow maps: sharp near the camera, coarser further away. The far ones are redrawn less often.
    const float ends[kCascades] = {8.0f, 24.0f, 75.0f};
    const float tx = std::tan(v.fovY * 0.5f) * aspect, ty = std::tan(v.fovY * 0.5f);
    bool fresh[kMaps];
    const bool jumped = glm::distance(v.camPos, shadowsAt_) > 60;         // somewhere else all at once: what the far maps hold is of no use there
    for (int c = 0; c < kCascades; ++c) {
        if (v.over > 0) {                                  // one map for all of it, whatever its height
            const float radius = v.over * std::sqrt(1 + aspect * aspect) + 4;
            fresh[c] = c == 0;
            const glm::vec3 lc = glm::vec3(glm::lookAt(v.sunDir, glm::vec3(0), glm::vec3(0, 1, 0)) * glm::vec4(v.camPos.x, 0, v.camPos.z, 1));
            cascade_[c] = glm::ortho(lc.x - radius, lc.x + radius, lc.y - radius, lc.y + radius, -lc.z - radius - 220.0f, -lc.z + radius + 10.0f) * glm::lookAt(v.sunDir, glm::vec3(0), glm::vec3(0, 1, 0));
            cascadeTexel_[c] = 2 * radius / static_cast<float>(set_.shadowSize);
            cascadeRadius_[c] = radius;
            g.shadow[c] = cascade_[c];
            g.splits[c] = 1e6f;
            g.texel[c] = cascadeTexel_[c];
            continue;
        }
        fresh[c] = frame_ == 0 || jumped || c == 0 || (c == 1 ? frame_ % 2 == 0 : frame_ % 4 == 1);
        if (fresh[c]) {
            const float n = c ? ends[c - 1] * 0.88f : 0.05f, e = ends[c] * (c ? 1.06f : 1.0f), k = tx * tx + ty * ty;
            float mid = 0.5f * (n + e) * (1 + k);
            if (mid > e) mid = e;
            const float radius = std::ceil(std::sqrt((e - mid) * (e - mid) + e * e * k) * 8.0f) / 8.0f + (c ? 0.6f : 0.0f);
            const glm::vec3 center = v.camPos + fwd * mid;
            const float texel = 2 * radius / static_cast<float>(set_.shadowSize);
            const glm::mat4 lv = glm::lookAt(v.sunDir, glm::vec3(0), std::abs(v.sunDir.y) > 0.99f ? glm::vec3(0, 0, 1) : glm::vec3(0, 1, 0));
            glm::vec3 lc = glm::vec3(lv * glm::vec4(center, 1));
            lc.x = std::floor(lc.x / texel) * texel;           // moving in whole texels stops edges from crawling
            lc.y = std::floor(lc.y / texel) * texel;
            cascade_[c] = glm::ortho(lc.x - radius, lc.x + radius, lc.y - radius, lc.y + radius, -lc.z - radius - 220.0f, -lc.z + radius + 10.0f) * lv;
            cascadeTexel_[c] = texel;
            cascadeRadius_[c] = radius;
        }
        g.shadow[c] = cascade_[c];
        g.splits[c] = ends[c];
        g.texel[c] = cascadeTexel_[c];
    }
    // One wide map around the camera for the rest, so that houses and trees far away stand on their shadows too.
    fresh[kWide] = v.over <= 0 && (frame_ == 0 || jumped || frame_ % 24 == 7);
    if (fresh[kWide]) {
        shadowsAt_ = v.camPos;
        const float radius = 270, texel = 2 * radius / static_cast<float>(set_.shadowSize);
        const glm::mat4 lv = glm::lookAt(v.sunDir, glm::vec3(0), std::abs(v.sunDir.y) > 0.99f ? glm::vec3(0, 0, 1) : glm::vec3(0, 1, 0));
        glm::vec3 lc = glm::vec3(lv * glm::vec4(v.camPos + fwd * 60.0f, 1));
        lc.x = std::floor(lc.x / texel) * texel;
        lc.y = std::floor(lc.y / texel) * texel;
        cascade_[kWide] = glm::ortho(lc.x - radius, lc.x + radius, lc.y - radius, lc.y + radius, -lc.z - radius - 220.0f, -lc.z + radius + 10.0f) * lv;
        cascadeTexel_[kWide] = texel;
        cascadeRadius_[kWide] = radius;
    }
    g.shadow[kWide] = cascade_[kWide];
    g.texel.w = cascadeTexel_[kWide];
    g.splits.w = v.over > 0 ? 1e6f : 270.0f;
    // Where the sky can be seen from, for rain and snow: a map from straight above, a few times a second.
    const bool weathered = sky.wet + sky.white + sky.rain + sky.snow > 0;
    fresh[kRain] = weathered && (frame_ % 16 == 3 || !rained_);
    rained_ = weathered;
    if (fresh[kRain]) {
        const float radius = 48, texel = 2 * radius / static_cast<float>(set_.shadowSize);
        const glm::mat4 lv = glm::lookAt(glm::vec3(0, 1, 0), glm::vec3(0), glm::vec3(0, 0, 1));
        glm::vec3 lc = glm::vec3(lv * glm::vec4(v.camPos + glm::normalize(glm::vec3(fwd.x, 0.001f, fwd.z)) * 26.0f, 1));
        lc.x = std::floor(lc.x / texel) * texel;
        lc.y = std::floor(lc.y / texel) * texel;
        cascade_[kRain] = glm::ortho(lc.x - radius, lc.x + radius, lc.y - radius, lc.y + radius, -200.0f, 30.0f) * lv;
        cascadeTexel_[kRain] = texel;
        cascadeRadius_[kRain] = radius;
    }
    g.shadow[kRain] = cascade_[kRain];
    glBindBuffer(GL_UNIFORM_BUFFER, uniforms_);
    glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof g, &g);

    // Sort objects into batches: all solid ones for shadows, visible ones for the picture, then glass.
    glm::vec4 planes[4];
    const glm::mat4 t = glm::transpose(g.viewProj);
    planes[0] = t[3] + t[0]; planes[1] = t[3] - t[0]; planes[2] = t[3] + t[1]; planes[3] = t[3] - t[1];
    for (auto& p : planes) p /= glm::length(glm::vec3(p));
    static std::vector<GpuInstance> out;
    out.clear();
    auto write = [&](const DrawItem& d, bool flat = false) {
        out.push_back({{d.rot.x, d.rot.y, d.rot.z, d.rot.w}, {d.pos, flat ? 0.0f : d.bevel}, {d.size, d.surface}, {d.tint, d.metallic}, {d.roughness, d.offset, d.glow, d.wear}});
    };
    auto visible = [&](const DrawItem& d) {
        const float r = glm::length(d.size) * 0.5f;
        for (const auto& p : planes) if (glm::dot(glm::vec3(p), d.pos) + p.w < -r) return false;
        return true;
    };
    // Too small to cover a pixel.
    const float dot = v.over > 0 ? static_cast<float>(rh_) * 0.5f / v.over : 0;                  // pixels per metre from above
    auto seen = [&](const DrawItem& d) { if (dot > 0) return glm::length(d.size) * dot > 0.9f; return glm::length(d.size) * focal * static_cast<float>(rh_) * 0.5f > 0.9f * glm::distance(d.pos, v.camPos); };
    // Does it throw a shadow into this map? Anything on the way to the sun counts.
    auto shades = [&](const DrawItem& d, int c) {
        const glm::vec4 q = cascade_[c] * glm::vec4(d.pos, 1);
        const float size = glm::length(d.size), edge = 1 + size * 0.5f / cascadeRadius_[c];
        return std::abs(q.x) < edge && std::abs(q.y) < edge && q.z < edge && size > cascadeTexel_[c] * 1.2f;
    };
    static std::vector<std::vector<const DrawItem*>> byMesh;
    byMesh.resize(ranges_.size());
    for (auto& l : byMesh) l.clear();
    // Crowns of trees are drawn as sheets of leaves, and so are pieces of them. Only hedges, which are boxes, stay solid.
    auto leaves = [](const DrawItem& d) {
        const int s = d.surface;
        if (d.glass || s > static_cast<int>(Surface::Frond) || s < static_cast<int>(Surface::Leaves) || s == static_cast<int>(Surface::Bark)) return MeshId::Count;
        if (s == static_cast<int>(Surface::Frond)) return MeshId::Fronds;
        return d.cell < 0 && d.mesh == MeshId::Box ? MeshId::Count : s == static_cast<int>(Surface::Leaves) ? MeshId::Leafy : MeshId::Needly;
    };
    auto shape = [&](const DrawItem& d) { if (const MeshId l = leaves(d); l != MeshId::Count) return static_cast<size_t>(l); return d.cell >= 0 ? static_cast<size_t>(MeshId::Count) + static_cast<size_t>(d.cell) : static_cast<size_t>(d.mesh); };
    std::vector<Batch> casters[kMaps], solid, glass;
    std::vector<const DrawItem*> clear;
    stats_ = {0, static_cast<int>(items.size())};
    for (const DrawItem& d : items) {
        if (!d.glass) byMesh[shape(d)].push_back(&d);
        else if (visible(d) && seen(d)) clear.push_back(&d);
    }
    for (int stage = 0; stage <= kMaps; ++stage) {
        const bool picture = stage == kMaps;
        if (!picture && !fresh[stage]) continue;
        // Boxes, nearly everything here, lose their rounded edges in shadows and where those would be thinner than a pixel.
        // In the picture the nearest come first, so that the graphics chip does not work on what they hide.
        static std::vector<std::pair<float, const DrawItem*>> list;
        for (size_t m = 0; m < byMesh.size(); ++m) {
            list.clear();
            for (const DrawItem* d : byMesh[m]) if (picture ? visible(*d) && seen(*d) : shades(*d, stage)) list.push_back({picture ? glm::distance(d->pos, v.camPos) - glm::length(d->size) * 0.5f : 0.0f, d});
            if (picture) std::sort(list.begin(), list.end(), [](auto& a, auto& b) { return a.first < b.first; });
            for (int far = 0; far < 2; ++far) {
                const int first = static_cast<int>(out.size());
                const bool crown = m == static_cast<size_t>(MeshId::Leafy) || m == static_cast<size_t>(MeshId::Needly), sheets = crown || m == static_cast<size_t>(MeshId::Fronds);
                for (auto& [near, d] : list) {
                    const bool flat = m == static_cast<size_t>(MeshId::Box) && (!picture || dot > 0 || d->bevel * focal * static_cast<float>(rh_) * 0.5f < 0.7f * near);
                    const bool few = crown && (picture ? near > (set_.fine ? 10.0f : 5.0f) * glm::length(d->size) || dot > 0 : stage >= 2);           // fewer, larger sheets from far away
                    if ((flat || few) == (far == 1)) write(*d, flat);
                }
                const int count = static_cast<int>(out.size()) - first;
                if (count) (picture ? solid : casters[stage]).push_back({!far ? m : crown ? m + 1 : static_cast<size_t>(MeshId::FlatBox), first, count, sheets});
                if (picture) stats_.drawn += count;
            }
        }
    }
    std::sort(clear.begin(), clear.end(), [&](auto* a, auto* b) { return glm::distance(a->pos, v.camPos) > glm::distance(b->pos, v.camPos); });
    for (const DrawItem* d : clear) {
        const int at = static_cast<int>(out.size());
        if (!glass.empty() && glass.back().mesh == shape(*d)) ++glass.back().count;
        else glass.push_back({shape(*d), at, 1});
        write(*d);
        ++stats_.drawn;
    }
    glBindVertexArray(meshVao_);
    glBindBuffer(GL_ARRAY_BUFFER, instances_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(out.size() * sizeof(GpuInstance)), out.data(), GL_STREAM_DRAW);

    glDisable(GL_BLEND);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDepthMask(GL_TRUE);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    if (skyDirty_) {
        pass(pSkyLut_, sky_.fbo, sky_.w, sky_.h);
        bind(Sky, GL_TEXTURE_2D, sky_.tex);
        glGenerateMipmap(GL_TEXTURE_2D);
        pass(pSkyBake_, cloud_.fbo, cloud_.w, cloud_.h);
        skyDirty_ = false;
    }
    auto use = [&](GLuint p, glm::ivec4 n) { glUseProgram(p); glUniform4i(glGetUniformLocation(p, "Pi"), n.x, n.y, n.z, n.w); };

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    for (int c = 0; c < kMaps; ++c) {
        if (!fresh[c]) continue;
        glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_[c]);
        glViewport(0, 0, set_.shadowSize, set_.shadowSize);
        glClear(GL_DEPTH_BUFFER_BIT);
        use(pDepth_, {c, 0, 0, 0});
        glBindVertexArray(meshVao_);
        glBindBuffer(GL_ARRAY_BUFFER, instances_);
        if (v.sunDir.y > -0.05f || c == kRain) {
            drawBatches(casters[c], false);
            use(pLeafDepth_, {c, 0, 0, 0});
            drawBatches(casters[c], true);
        }
    }
    glEnable(GL_CULL_FACE);
    if (set_.ambientOcclusion) {
        glBindFramebuffer(GL_FRAMEBUFFER, preFbo_);
        glViewport(0, 0, aoRaw_.w, aoRaw_.h);
        glClearColor(0.5f, 1, 0.5f, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        use(pPrepass_, {-1, 0, 0, 0});
        drawBatches(solid, false);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        pass(pAo_, aoRaw_.fbo, aoRaw_.w, aoRaw_.h);
        bind(Src, GL_TEXTURE_2D, aoRaw_.tex);
        pass(pAoBlur_, ao_.fbo, ao_.w, ao_.h);
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_CULL_FACE);
    }

    glBindFramebuffer(GL_FRAMEBUFFER, msFbo_ ? msFbo_ : hdr_.fbo);
    glViewport(0, 0, rw_, rh_);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    const GLuint lit = pForward_[set_.fine ? 1 : 0];
    use(lit, {-1, 0, 0, 0});
    glBindVertexArray(meshVao_);
    glBindBuffer(GL_ARRAY_BUFFER, instances_);
    drawBatches(solid, false);
    glDisable(GL_CULL_FACE);
    use(pLeaf_, {-1, 0, 0, 0});
    drawBatches(solid, true);
    // Grass, if any can grow around here and the ground is close enough to see it.
    bool lawn = false;
    if (set_.grass && v.over <= 0) for (int j = -3; j <= 3; ++j) for (int i = -3; i <= 3; ++i) {
        const glm::ivec2 p = glm::ivec2(glm::vec2(v.camPos.x, v.camPos.z) - climate::kLo) + glm::ivec2(i, j) * 7;
        if (p.x < 0 || p.y < 0 || p.x >= groundWide_ || static_cast<size_t>((p.y + 1) * groundWide_) > ground_.size()) continue;
        const glm::vec2 g = ground_[static_cast<size_t>(p.y * groundWide_ + p.x)];
        lawn |= g.y > 0 && v.camPos.y - g.x < 30;
    }
    if (lawn) {
        const int side = set_.fine ? 190 : 104, blades = set_.fine ? 5 : 3;
        use(pGrass_, {side, blades, set_.fine ? 20 : 25, 0});
        glBindVertexArray(emptyVao_);
        glDrawArraysInstanced(GL_TRIANGLES, 0, blades * 9, side * side);
    }
    glDepthMask(GL_FALSE);
    pass(pSky_, msFbo_ ? msFbo_ : hdr_.fbo, rw_, rh_, {v.over > 0, 0, 0, 0});         // at the far plane, only where nothing else is
    if (!glass.empty()) {
        glEnable(GL_CULL_FACE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        use(lit, {-1, 1, 0, 0});
        glBindVertexArray(meshVao_);
        glBindBuffer(GL_ARRAY_BUFFER, instances_);
        drawBatches(glass, false);
        glDisable(GL_BLEND);
        glDisable(GL_CULL_FACE);
    }
    if (!dust.empty()) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(pDust_);
        glBindVertexArray(dustVao_);
        glBindBuffer(GL_ARRAY_BUFFER, dustData_);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(dust.size() * sizeof(Dust)), dust.data(), GL_STREAM_DRAW);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, static_cast<GLsizei>(dust.size()));
        glDisable(GL_BLEND);
    }
    if (const float most = std::max(sky.rain, sky.snow); most > 0.02f) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        use(pRain_, {0, 0, sky.snow > sky.rain, 0});
        glBindVertexArray(emptyVao_);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, static_cast<GLsizei>(most * 2600));
        glDisable(GL_BLEND);
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_DEPTH_TEST);
    if (msFbo_) {
        glBindFramebuffer(GL_READ_FRAMEBUFFER, msFbo_);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, hdr_.fbo);
        glBlitFramebuffer(0, 0, rw_, rh_, 0, 0, rw_, rh_, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    }

    // Glow: shrink the picture step by step, then blend the blurred copies back up.
    if (set_.bloom > 0) {
        for (size_t m = 0; m < bloom_.size(); ++m) {
            bind(Src, GL_TEXTURE_2D, m ? bloom_[m - 1].tex : hdr_.tex);
            pass(pBloom_, bloom_[m].fbo, bloom_[m].w, bloom_[m].h, {0, 0, 0, 0});
        }
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);
        for (size_t m = bloom_.size() - 1; m > 0; --m) {
            bind(Src, GL_TEXTURE_2D, bloom_[m].tex);
            pass(pBloom_, bloom_[m - 1].fbo, bloom_[m - 1].w, bloom_[m - 1].h, {1, 0, 0, 0});
        }
        glDisable(GL_BLEND);
    }
    bind(Src, GL_TEXTURE_2D, noise_);
    pass(pFinal_, into_ ? into_->fbo : 0, width, height, {into_ ? 1 : 0, 0, 0, 0});
    if (into_) { frame_ = 0; return; }
    glActiveTexture(GL_TEXTURE0 + static_cast<GLenum>(Scratch));       // the interface may bind its own textures here
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    ++frame_;
}

void Renderer::picture(Picture& into, const FrameView& v, const std::vector<DrawItem>& items, int width, int height) {
    if (into.w != width || into.h != height) {
        glDeleteTextures(1, &into.tex);
        glDeleteFramebuffers(1, &into.fbo);
        const Target t = target(width, height, GL_RGBA8, 4);
        into = {t.tex, t.fbo, width, height};
    }
    const GraphicsSettings mine = set_;
    set_.ambientOcclusion = false;
    set_.renderScale = 1.4f;                                  // drawn larger, then shrunk: clean edges
    set_.bloom = 0;
    set_.brightness = 1;
    into_ = &into;
    frame_ = 0;                                               // all its shadows are its own
    draw(v, items, {}, width, height);
    into_ = nullptr;
    set_ = mine;
    bind(Scratch, GL_TEXTURE_2D, into.tex);
    glGenerateMipmap(GL_TEXTURE_2D);
}

std::vector<uint8_t> Renderer::read(const Picture& p) const {
    std::vector<uint8_t> four(static_cast<size_t>(p.w * p.h) * 4), three(static_cast<size_t>(p.w * p.h) * 3);
    glBindFramebuffer(GL_FRAMEBUFFER, p.fbo);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, p.w, p.h, GL_RGBA, GL_UNSIGNED_BYTE, four.data());
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    for (size_t i = 0; i < four.size() / 4; ++i) for (size_t k = 0; k < 3; ++k) three[i * 3 + k] = four[i * 4 + k];
    return three;
}

void Renderer::load(Picture& into, const uint8_t* colours, int width, int height) {
    std::vector<uint8_t> four(static_cast<size_t>(width * height) * 4, 255);
    for (size_t i = 0; i < four.size() / 4; ++i) for (size_t k = 0; k < 3; ++k) four[i * 4 + k] = colours[i * 3 + k];
    const Target t = target(width, height, GL_RGBA8, 4);
    into = {t.tex, t.fbo, width, height};
    bind(Scratch, GL_TEXTURE_2D, into.tex);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, four.data());
    glGenerateMipmap(GL_TEXTURE_2D);
}

void Renderer::drop(Picture& p) {
    glDeleteTextures(1, &p.tex);
    glDeleteFramebuffers(1, &p.fbo);
    p = {};
}

void Renderer::sheet(int which, const std::vector<Vertex>& points, const std::vector<uint8_t>& wet) {
    const MeshRange& r = ranges_[static_cast<size_t>(MeshId::Count) + static_cast<size_t>(sheetCell(which))];
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, vertices_);
    glBufferSubData(GL_ARRAY_BUFFER, static_cast<GLintptr>(r.vertexOffset) * static_cast<GLintptr>(sizeof(Vertex)), static_cast<GLsizeiptr>(points.size() * sizeof(Vertex)), points.data());
    // Only the squares with something in them are drawn. The rest of the list stays empty triangles.
    const glm::ivec2 n = sheetSize(which);
    std::vector<uint32_t> ix;
    ix.reserve(r.indexCount);
    const uint32_t first = static_cast<uint32_t>(r.vertexOffset);
    for (int j = 0; j + 1 < n.y; ++j) for (int i = 0; i + 1 < n.x; ++i) {
        const uint32_t a = static_cast<uint32_t>(j * n.x + i), c = a + static_cast<uint32_t>(n.x);
        if (wet[a] || wet[a + 1] || wet[c] || wet[c + 1]) for (uint32_t v : {a, c, a + 1, a + 1, c, c + 1}) ix.push_back(v + first);
    }
    ix.resize(r.indexCount, first);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indices_);
    glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLintptr>(r.firstIndex) * 4, static_cast<GLsizeiptr>(ix.size() * 4), ix.data());
}

void Renderer::pit(int slot, const std::vector<Vertex>& points, const std::vector<uint32_t>& corners) {
    const MeshRange& r = ranges_[static_cast<size_t>(MeshId::Count) + static_cast<size_t>(pitCell(slot))];
    std::vector<uint32_t> ix(r.indexCount, static_cast<uint32_t>(r.vertexOffset));
    for (size_t i = 0; i < corners.size() && i < ix.size(); ++i) ix[i] += corners[i];
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, vertices_);
    glBufferSubData(GL_ARRAY_BUFFER, static_cast<GLintptr>(r.vertexOffset) * static_cast<GLintptr>(sizeof(Vertex)), static_cast<GLsizeiptr>(points.size() * sizeof(Vertex)), points.data());
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indices_);
    glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLintptr>(r.firstIndex) * 4, static_cast<GLsizeiptr>(ix.size() * 4), ix.data());
}

void Renderer::dug(glm::ivec2 at, glm::ivec2 size, const std::vector<uint8_t>& shares) {
    const std::vector<uint8_t> none(shares.empty() ? static_cast<size_t>(size.x * size.y) : 0, 0);
    bind(Dug, GL_TEXTURE_2D, dug_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexSubImage2D(GL_TEXTURE_2D, 0, at.x, at.y, size.x, size.y, GL_RED, GL_UNSIGNED_BYTE, shares.empty() ? none.data() : shares.data());
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
}

void Renderer::page(int width, int height) {
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width, height);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0.035f, 0.047f, 0.059f, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glActiveTexture(GL_TEXTURE0 + static_cast<GLenum>(Scratch));
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

void Renderer::field(const std::vector<glm::vec2>& points, int width, int height) {
    bind(Field, GL_TEXTURE_2D, field_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RG16F, width, height, 0, GL_RG, GL_FLOAT, points.data());
    ground_ = points;
    groundWide_ = width;
}
} // namespace fr
