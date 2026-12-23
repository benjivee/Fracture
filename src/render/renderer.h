#pragma once
// Draws one frame: sun shadows, surface depth, contact shading, lit surfaces, sky, glass, bloom, film look.
#include "render/meshes.h"
#include "render/vk.h"
#include <array>
#include <glm/gtc/quaternion.hpp>
#include <memory>
#include <optional>

struct SDL_Window;

namespace fr {

struct DrawItem {
    MeshId mesh = MeshId::Box;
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
    bool glass = false;
};

struct GraphicsSettings {
    int msaa = 4;             // 1, 2, 4 or 8 samples
    int shadowSize = 2048;
    bool ambientOcclusion = true;
    float bloom = 0.10f;
    float renderScale = 1.0f;
    bool vsync = true;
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
    Renderer(SDL_Window* window, const GraphicsSettings& s, bool validate);
    ~Renderer();
    void apply(const GraphicsSettings& s);
    void draw(const FrameView& view, const std::vector<DrawItem>& items);   // call after ImGui::Render()
    void requestScreenshot(std::string path) { shotPath_ = std::move(path); }
    void resized() { rebuild_ = true; }
    const char* gpuName() const { return dev_.props.deviceName; }
    int maxMsaa() const;
    int validationMessages() const { return dev_.validationMessages; }
    FrameStats stats() const { return stats_; }

private:
    static constexpr int kFrames = 2, kMaxItems = 16384, kBloom = 6, kCascades = 4;
    struct Batch { MeshId mesh; uint32_t first, count; };
    struct PerFrame {
        VkCommandPool pool; VkCommandBuffer cb; VkFence fence; VkSemaphore acquired;
        Buffer uniform, instances; VkDescriptorSet set;
    };
    void makeSwapchain();
    void dropSwapchain();
    void makeTargets();
    void dropTargets();
    void makePipelines();
    void dropPipelines();
    void makeShadowMap();
    void makeMaterialTextures();
    void writeSets();
    void updateSun(glm::vec3 dir);
    void drawBatches(VkCommandBuffer cb, const std::vector<Batch>& b);
    void fullscreen(VkCommandBuffer cb, VkPipeline p, VkImageView target, VkExtent2D size, VkDescriptorSet src = VK_NULL_HANDLE, bool load = false);
    void push(VkCommandBuffer cb, glm::ivec4 i, glm::vec4 f = {});
    VkDescriptorSet sourceSet(VkImageView view);
    void saveShot();

    SDL_Window* window_;
    Device dev_;
    GraphicsSettings set_;
    std::array<PerFrame, kFrames> frames_{};
    int frame_ = 0;

    VkSwapchainKHR swapchain_ = VK_NULL_HANDLE;
    std::vector<VkImage> swapImages_;
    std::vector<VkSemaphore> rendered_;
    VkExtent2D size_{}, render_{};
    bool rebuild_ = false;

    Image depth_, normals_, ao_, aoRaw_, hdr_, msColor_, msDepth_, bloom_, final_, shadow_, sky_, albedo_, detail_;
    Buffer vertices_, indices_;
    MeshRange ranges_[static_cast<int>(MeshId::Count)];

    VkDescriptorSetLayout frameLayout_ = VK_NULL_HANDLE, sourceLayout_ = VK_NULL_HANDLE, genLayout_ = VK_NULL_HANDLE;
    VkDescriptorPool pool_ = VK_NULL_HANDLE, sourcePool_ = VK_NULL_HANDLE;
    VkPipelineLayout layout_ = VK_NULL_HANDLE;
    VkSampler linear_, clamp_, nearest_, shadowSampler_, skySampler_;
    VkPipeline pShadow_{}, pDepth_{}, pOpaque_{}, pGlass_{}, pSky_{}, pSkyLut_{}, pAo_{}, pAoBlur_{}, pBloomDown_{}, pBloomUp_{}, pFinal_{};
    std::vector<VkDescriptorSet> bloomSets_;
    VkDescriptorSet hdrSet_{}, aoSet_{};

    glm::vec3 sunDir_{0}, sunColor_{1};
    glm::vec3 sh_[9]{};
    float exposure_ = 0.2f;
    bool skyDirty_ = true;
    std::string shotPath_;
    Buffer shot_;
    FrameStats stats_;
};
} // namespace fr
