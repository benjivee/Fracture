#pragma once
// Draws one frame with WebGL 2: sun shadows, contact shading, lit surfaces, sky, glass, glow, film look.
// Everything costly can be turned down, because the game has to run on small integrated graphics chips.
#include "render/item.h"
#include <GLES3/gl3.h>
#include <array>
#include <glm/gtc/quaternion.hpp>
#include <string>

namespace fr {

struct Dust { glm::vec3 pos; float size; glm::vec4 color; float turn; };   // one soft puff

struct GraphicsSettings {
    int msaa = 1;             // 1, 2 or 4 samples
    int shadowSize = 1024;
    bool ambientOcclusion = false;
    bool grass = true;        // blades of grass around the camera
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
    struct Sky { float cover = 0, dark = 0, fog = 0, rain = 0, snow = 0, wet = 0, white = 0, flash = 0; glm::vec3 wind{0}; float dust = 0; } sky;     // the weather
    float over = 0;           // when not 0: from straight above without perspective, this many metres from the middle to the upper edge
};

struct Picture { GLuint tex = 0, fbo = 0; int w = 0, h = 0; };                 // the world drawn into a texture, for the map

struct FrameStats { int drawn = 0, total = 0; };

class Renderer {
public:
    explicit Renderer(const GraphicsSettings& s);          // needs a current WebGL 2 context
    float prepare();                                       // does a little start-up work; 1 when ready
    void apply(const GraphicsSettings& s) { set_ = s; }
    void draw(const FrameView& view, const std::vector<DrawItem>& items, const std::vector<Dust>& dust, int width, int height);  // after ImGui::Render()
    void picture(Picture& into, const FrameView& view, const std::vector<DrawItem>& items, int width, int height);
    std::vector<uint8_t> read(const Picture& p) const;    // its colours, three bytes each, from the bottom up
    void load(Picture& into, const uint8_t* colours, int width, int height);
    void drop(Picture& p);
    void sheet(int which, const std::vector<Vertex>& points, const std::vector<uint8_t>& wet);     // the surface of the moving water, as one vertex for each square
    void pit(int slot, const std::vector<Vertex>& points, const std::vector<uint32_t>& corners);      // the ground of one tile with craters
    void dug(glm::ivec2 at, glm::ivec2 size, const std::vector<uint8_t>& shares);         // where the ground as it was built is gone: a part of dig::kPicture; no list: nowhere
    void page(int width, int height);                      // only the interface, when it covers the whole world
    const std::string& gpuName() const { return gpu_; }
    int maxMsaa() const { return maxMsaa_; }
    void field(const std::vector<glm::vec2>& points, int width, int height);          // heights of the ground and where grass grows, see game/meadow.h
    FrameStats stats() const { return stats_; }

private:
    static constexpr int kBloom = 5, kCascades = 3, kRain = 3, kWide = 4, kMaps = 5, kSurfaces = 21, kTexture = 512;
    struct Batch { size_t mesh; int first, count; bool leaves = false; };
    struct Target { GLuint tex = 0, fbo = 0; int w = 0, h = 0; };
    GLuint program(const char* vert, const char* frag, const std::string& defines = "");
    Target target(int w, int h, GLenum internal, int mips = 1);
    void drop(Target& t);
    void resize(int w, int h);
    void makeShadowMap();
    void pass(GLuint prog, GLuint fbo, int w, int h, glm::ivec4 p = {});
    void drawBatches(const std::vector<Batch>& b, bool leaves);
    void updateSun(glm::vec3 dir);

    GraphicsSettings set_, built_;
    std::string gpu_;
    int maxMsaa_ = 1, step_ = 0, width_ = 0, height_ = 0, rw_ = 0, rh_ = 0, frame_ = 0;
    GLenum hdrFormat_ = GL_R11F_G11F_B10F;
    GLuint meshVao_ = 0, emptyVao_ = 0, vertices_ = 0, indices_ = 0, instances_ = 0, uniforms_ = 0;
    GLuint dustVao_ = 0, dustData_ = 0, pDust_ = 0, pRain_ = 0, pLeaf_ = 0, pLeafDepth_ = 0, pGrass_ = 0;
    std::vector<MeshRange> ranges_;
    GLuint albedo_ = 0, detail_ = 0, noise_ = 0, land_ = 0, field_ = 0, dug_ = 0, shadow_ = 0, shadowFbo_[kMaps]{}, materialFbo_ = 0;
    GLuint msFbo_ = 0, msColor_ = 0, msDepth_ = 0, sceneFbo_ = 0, sceneDepth_ = 0, preFbo_ = 0, preDepth_ = 0, normals_ = 0;
    Target sky_, cloud_, hdr_, aoRaw_, ao_;
    std::vector<Target> bloom_;
    GLuint pMaterials_ = 0, pDepth_ = 0, pPrepass_ = 0, pForward_[2]{}, pSky_ = 0, pSkyLut_ = 0, pSkyBake_ = 0, pAo_ = 0, pAoBlur_ = 0, pBloom_ = 0, pFinal_ = 0;
    glm::mat4 cascade_[kMaps]{};              // three near ones, one straight down for where rain gets to, and one for all that is far away
    glm::vec3 shadowsAt_{1e6f};                            // where the camera was when the widest shadow map was drawn
    float cascadeTexel_[kMaps]{}, cascadeRadius_[kMaps]{};
    glm::vec3 sunDir_{0}, sunColor_{1}, sh_[9]{}, fall_{0};
    glm::vec4 clouds_{0};                        // the light of the clouds, and how closed they are
    float bakedCover_ = 0, bakedDark_ = 0, lastTime_ = 0;
    float exposure_ = 0.2f;
    bool skyDirty_ = true, rained_ = false;
    std::vector<glm::vec2> ground_;              // what field() got
    int groundWide_ = 0;
    FrameStats stats_;
    const Picture* into_ = nullptr;              // where draw() leaves the picture; the page when null
};
} // namespace fr
