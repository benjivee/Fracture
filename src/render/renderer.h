#pragma once
// Draws one frame with WebGL 2: sun shadows, contact shading, lit surfaces, sky, glass, glow, film look.
// Everything costly can be turned down, because the game has to run on small integrated graphics chips.
#include "render/meshes.h"
#include <GLES3/gl3.h>
#include <array>
#include <glm/gtc/quaternion.hpp>
#include <string>

namespace fr {

struct DrawItem {
    MeshId mesh = MeshId::Box;
    int cell = -1;            // draws this cut piece instead of `mesh`
    glm::vec3 pos{0};
    glm::quat rot{1, 0, 0, 0};
    glm::vec3 size{1};
    float bevel = 0;          // rounded edge in metres, boxes only
    int surface = 0;          // texture layer
    glm::vec3 tint{1};
    float metallic = 0;
    float roughness = 1;      // multiplies the texture's own roughness
    float offset = 0;         // shifts the texture so neighbours differ
    float glow = 0;
    float wear = 0;           // 0 new, 1 about to break: draws cracks
    bool glass = false;
};

struct Dust { glm::vec3 pos; float size; glm::vec4 color; float turn; };   // one soft puff

struct GraphicsSettings {
    int msaa = 1;             // 1, 2 or 4 samples
    int shadowSize = 1024;
    bool ambientOcclusion = false;
    bool fine = false;        // softer shadows and textures blended from three sides
    float bloom = 0.10f;
    float renderScale = 0.8f;
    float brightness = 1.0f;
    bool operator==(const GraphicsSettings&) const = default;
};

struct FrameView {
    glm::vec3 camPos{0};
    glm::quat camRot{1, 0, 0, 0};
    float fovY = 1.2f;
    glm::vec3 sunDir{0, 1, 0};
    float time = 0;
};

struct FrameStats { int drawn = 0, total = 0; };

class Renderer {
public:
    explicit Renderer(const GraphicsSettings& s);          // needs a current WebGL 2 context
    float prepare();                                       // does a little start-up work; 1 when ready
    void apply(const GraphicsSettings& s) { set_ = s; }
    void draw(const FrameView& view, const std::vector<DrawItem>& items, const std::vector<Dust>& dust, int width, int height);  // after ImGui::Render()
    const std::string& gpuName() const { return gpu_; }
    int maxMsaa() const { return maxMsaa_; }
    FrameStats stats() const { return stats_; }

private:
    static constexpr int kMaxItems = 16384, kBloom = 5, kCascades = 3, kSurfaces = 15, kTexture = 512;
    struct Batch { size_t mesh; int first, count; };
    struct Target { GLuint tex = 0, fbo = 0; int w = 0, h = 0; };
    GLuint program(const char* vert, const char* frag, const std::string& defines = "");
    Target target(int w, int h, GLenum internal, int mips = 1);
    void drop(Target& t);
    void resize(int w, int h);
    void makeShadowMap();
    void pass(GLuint prog, GLuint fbo, int w, int h, glm::ivec4 p = {});
    void drawBatches(const std::vector<Batch>& b);
    void updateSun(glm::vec3 dir);

    GraphicsSettings set_, built_;
    std::string gpu_;
    int maxMsaa_ = 1, step_ = 0, width_ = 0, height_ = 0, rw_ = 0, rh_ = 0, frame_ = 0;
    GLenum hdrFormat_ = GL_R11F_G11F_B10F;
    GLuint meshVao_ = 0, emptyVao_ = 0, vertices_ = 0, indices_ = 0, instances_ = 0, uniforms_ = 0;
    GLuint dustVao_ = 0, dustData_ = 0, pDust_ = 0;
    std::vector<MeshRange> ranges_;
    GLuint albedo_ = 0, detail_ = 0, noise_ = 0, shadow_ = 0, shadowFbo_[kCascades]{}, materialFbo_ = 0;
    GLuint msFbo_ = 0, msColor_ = 0, msDepth_ = 0, sceneFbo_ = 0, sceneDepth_ = 0, preFbo_ = 0, preDepth_ = 0, normals_ = 0;
    Target sky_, cloud_, hdr_, aoRaw_, ao_;
    std::vector<Target> bloom_;
    GLuint pMaterials_ = 0, pDepth_ = 0, pPrepass_ = 0, pForward_[2]{}, pSky_ = 0, pSkyLut_ = 0, pSkyBake_ = 0, pAo_ = 0, pAoBlur_ = 0, pBloom_ = 0, pFinal_ = 0;
    glm::mat4 cascade_[kCascades]{};
    float cascadeTexel_[kCascades]{};
    glm::vec3 sunDir_{0}, sunColor_{1}, sh_[9]{};
    float exposure_ = 0.2f;
    bool skyDirty_ = true;
    FrameStats stats_;
};
} // namespace fr
