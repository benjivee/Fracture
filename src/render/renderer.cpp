#include "render/renderer.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cstring>
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <imgui.h>
#include <imgui_impl_vulkan.h>
#include <stb_image_write.h>

#include "ao_blur_frag.h"
#include "ao_frag.h"
#include "bloom_frag.h"
#include "final_frag.h"
#include "forward_frag.h"
#include "fullscreen_vert.h"
#include "materials_comp.h"
#include "mesh_vert.h"
#include "prepass_frag.h"
#include "sky_frag.h"
#include "skylut_frag.h"

namespace fr {
namespace atmosphere {
using namespace glm;
#include "../../shaders/sky_shared.glsl"
} // namespace atmosphere

namespace {
constexpr VkFormat kHdr = VK_FORMAT_R16G16B16A16_SFLOAT, kDepth = VK_FORMAT_D32_SFLOAT, kNormal = VK_FORMAT_A2B10G10R10_UNORM_PACK32,
                   kAo = VK_FORMAT_R8_UNORM, kFinal = VK_FORMAT_R8G8B8A8_UNORM;
constexpr int kSurfaces = 15, kTexture = 1024;
constexpr float kNear = 0.05f;

struct GpuInstance { glm::vec4 rot, pos, size, tint, misc; };
struct GpuFrame {
    glm::mat4 viewProj, invViewProj, shadow[4];
    glm::vec4 splits, texel, cam, camFwd, sun, sunColor, screen, opts, sh[9];
};
struct PushData { glm::ivec4 i; glm::vec4 f; };
#define CODE(x) x, sizeof(x)

VkRenderingAttachmentInfo attach(VkImageView v, VkImageLayout l, bool load, VkClearValue clear = {}) {
    VkRenderingAttachmentInfo a{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    a.imageView = v;
    a.imageLayout = l;
    a.loadOp = load ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR;
    a.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    a.clearValue = clear;
    return a;
}
void begin(VkCommandBuffer cb, VkExtent2D size, const VkRenderingAttachmentInfo* color, const VkRenderingAttachmentInfo* depth) {
    VkRenderingInfo r{VK_STRUCTURE_TYPE_RENDERING_INFO};
    r.renderArea = {{0, 0}, size};
    r.layerCount = 1;
    r.colorAttachmentCount = color ? 1 : 0;
    r.pColorAttachments = color;
    r.pDepthAttachment = depth;
    vkCmdBeginRendering(cb, &r);
    const VkViewport v{0, 0, static_cast<float>(size.width), static_cast<float>(size.height), 0, 1};
    const VkRect2D s{{0, 0}, size};
    vkCmdSetViewport(cb, 0, 1, &v);
    vkCmdSetScissor(cb, 0, 1, &s);
}
constexpr VkImageLayout kColorOut = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, kDepthOut = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
                        kRead = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
} // namespace

Renderer::Renderer(SDL_Window* window, const GraphicsSettings& s, bool validate) : window_(window), dev_(window, validate), set_(s) {
    set_.msaa = std::min(set_.msaa, maxMsaa());
    linear_ = dev_.sampler(VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_REPEAT, 8);
    clamp_ = dev_.sampler(VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE);
    nearest_ = dev_.sampler(VK_FILTER_NEAREST, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE);
    skySampler_ = dev_.sampler(VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_REPEAT);
    shadowSampler_ = dev_.sampler(VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER, 0, true);

    // Descriptor layouts
    std::array<VkDescriptorSetLayoutBinding, 11> b{};
    for (uint32_t i = 0; i < b.size(); ++i) {
        b[i].binding = i;
        b[i].descriptorCount = 1;
        b[i].stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
        b[i].descriptorType = i == 0 ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER : i == 1 ? VK_DESCRIPTOR_TYPE_STORAGE_BUFFER : VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    }
    VkDescriptorSetLayoutCreateInfo lc{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    lc.bindingCount = static_cast<uint32_t>(b.size());
    lc.pBindings = b.data();
    VK_TRY(vkCreateDescriptorSetLayout(dev_.device, &lc, nullptr, &frameLayout_));
    VkDescriptorSetLayoutBinding one{0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
    lc.bindingCount = 1;
    lc.pBindings = &one;
    VK_TRY(vkCreateDescriptorSetLayout(dev_.device, &lc, nullptr, &sourceLayout_));
    const VkDescriptorSetLayout sets[] = {frameLayout_, sourceLayout_};
    VkPushConstantRange pr{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(PushData)};
    VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    pl.setLayoutCount = 2;
    pl.pSetLayouts = sets;
    pl.pushConstantRangeCount = 1;
    pl.pPushConstantRanges = &pr;
    VK_TRY(vkCreatePipelineLayout(dev_.device, &pl, nullptr, &layout_));

    const VkDescriptorPoolSize ps[] = {{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, kFrames}, {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, kFrames},
                                       {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, kFrames * 9}, {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 2}};
    VkDescriptorPoolCreateInfo dp{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dp.maxSets = kFrames + 1;
    dp.poolSizeCount = 4;
    dp.pPoolSizes = ps;
    VK_TRY(vkCreateDescriptorPool(dev_.device, &dp, nullptr, &pool_));
    const VkDescriptorPoolSize ps2{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 32};
    dp.maxSets = 32;
    dp.poolSizeCount = 1;
    dp.pPoolSizes = &ps2;
    VK_TRY(vkCreateDescriptorPool(dev_.device, &dp, nullptr, &sourcePool_));

    for (PerFrame& f : frames_) {
        VkCommandPoolCreateInfo pc{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
        pc.queueFamilyIndex = dev_.family;
        VK_TRY(vkCreateCommandPool(dev_.device, &pc, nullptr, &f.pool));
        VkCommandBufferAllocateInfo a{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        a.commandPool = f.pool;
        a.commandBufferCount = 1;
        VK_TRY(vkAllocateCommandBuffers(dev_.device, &a, &f.cb));
        VkFenceCreateInfo fc{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        fc.flags = VK_FENCE_CREATE_SIGNALED_BIT;
        VK_TRY(vkCreateFence(dev_.device, &fc, nullptr, &f.fence));
        VkSemaphoreCreateInfo sc{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        VK_TRY(vkCreateSemaphore(dev_.device, &sc, nullptr, &f.acquired));
        f.uniform = dev_.buffer(sizeof(GpuFrame), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, true);
        f.instances = dev_.buffer(sizeof(GpuInstance) * kMaxItems, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true);
        VkDescriptorSetAllocateInfo da{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        da.descriptorPool = pool_;
        da.descriptorSetCount = 1;
        da.pSetLayouts = &frameLayout_;
        VK_TRY(vkAllocateDescriptorSets(dev_.device, &da, &f.set));
    }

    const MeshData m = buildMeshes();
    std::copy(std::begin(m.ranges), std::end(m.ranges), std::begin(ranges_));
    vertices_ = dev_.buffer(m.vertices.size() * sizeof(Vertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, false);
    indices_ = dev_.buffer(m.indices.size() * 4, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, false);
    dev_.upload(vertices_, m.vertices.data(), vertices_.size);
    dev_.upload(indices_, m.indices.data(), indices_.size);

    sky_ = dev_.image({kHdr, {512, 256}, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, 8, 1, VK_SAMPLE_COUNT_1_BIT, false, true});
    makeMaterialTextures();
    makeShadowMap();
    makePipelines();
    makeSwapchain();
    makeTargets();

    ImGui_ImplVulkan_InitInfo ii{};
    ii.ApiVersion = VK_API_VERSION_1_3;
    ii.Instance = dev_.instance;
    ii.PhysicalDevice = dev_.gpu;
    ii.Device = dev_.device;
    ii.QueueFamily = dev_.family;
    ii.Queue = dev_.queue;
    ii.DescriptorPoolSize = 16;
    ii.MinImageCount = 2;
    ii.ImageCount = std::max<uint32_t>(2, static_cast<uint32_t>(swapImages_.size()));
    ii.UseDynamicRendering = true;
    static const VkFormat fmt = kFinal;
    ii.PipelineInfoMain.PipelineRenderingCreateInfo = {VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
    ii.PipelineInfoMain.PipelineRenderingCreateInfo.colorAttachmentCount = 1;
    ii.PipelineInfoMain.PipelineRenderingCreateInfo.pColorAttachmentFormats = &fmt;
    ImGui_ImplVulkan_Init(&ii);
}

Renderer::~Renderer() {
    vkDeviceWaitIdle(dev_.device);
    ImGui_ImplVulkan_Shutdown();
    dropTargets();
    dropSwapchain();
    dropPipelines();
    for (Image* i : {&shadow_, &sky_, &albedo_, &detail_}) dev_.destroy(*i);
    dev_.destroy(vertices_);
    dev_.destroy(indices_);
    dev_.destroy(shot_);
    for (PerFrame& f : frames_) {
        dev_.destroy(f.uniform);
        dev_.destroy(f.instances);
        vkDestroyFence(dev_.device, f.fence, nullptr);
        vkDestroySemaphore(dev_.device, f.acquired, nullptr);
        vkDestroyCommandPool(dev_.device, f.pool, nullptr);
    }
    vkDestroyDescriptorPool(dev_.device, pool_, nullptr);
    vkDestroyDescriptorPool(dev_.device, sourcePool_, nullptr);
    vkDestroyPipelineLayout(dev_.device, layout_, nullptr);
    for (auto l : {frameLayout_, sourceLayout_, genLayout_}) vkDestroyDescriptorSetLayout(dev_.device, l, nullptr);
}

int Renderer::maxMsaa() const {
    for (int s : {8, 4, 2}) if (dev_.sampleCounts & static_cast<uint32_t>(s)) return s;
    return 1;
}

void Renderer::makeMaterialTextures() {
    const uint32_t mips = 11;
    for (Image* i : {&albedo_, &detail_})
        *i = dev_.image({VK_FORMAT_R8G8B8A8_UNORM, {kTexture, kTexture},
                         VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                         mips, kSurfaces, VK_SAMPLE_COUNT_1_BIT, true, false});
    VkDescriptorSetLayoutBinding b[2] = {{0, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr},
                                         {1, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr}};
    VkDescriptorSetLayoutCreateInfo lc{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    lc.bindingCount = 2;
    lc.pBindings = b;
    VK_TRY(vkCreateDescriptorSetLayout(dev_.device, &lc, nullptr, &genLayout_));
    VkPushConstantRange pr{VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(PushData)};
    VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    pl.setLayoutCount = 1;
    pl.pSetLayouts = &genLayout_;
    pl.pushConstantRangeCount = 1;
    pl.pPushConstantRanges = &pr;
    VkPipelineLayout layout;
    VK_TRY(vkCreatePipelineLayout(dev_.device, &pl, nullptr, &layout));
    VkComputePipelineCreateInfo cc{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
    cc.stage = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};
    cc.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    cc.stage.module = dev_.shader(CODE(spv_materials_comp));
    cc.stage.pName = "main";
    cc.layout = layout;
    VkPipeline pipe;
    VK_TRY(vkCreateComputePipelines(dev_.device, VK_NULL_HANDLE, 1, &cc, nullptr, &pipe));
    vkDestroyShaderModule(dev_.device, cc.stage.module, nullptr);

    // Storage views may only cover one mip.
    VkImageView views[2];
    VkDescriptorImageInfo ii[2]{};
    for (int k = 0; k < 2; ++k) {
        VkImageViewCreateInfo v{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        v.image = k ? detail_.handle : albedo_.handle;
        v.viewType = VK_IMAGE_VIEW_TYPE_2D_ARRAY;
        v.format = VK_FORMAT_R8G8B8A8_UNORM;
        v.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, kSurfaces};
        VK_TRY(vkCreateImageView(dev_.device, &v, nullptr, &views[k]));
        ii[k] = {VK_NULL_HANDLE, views[k], VK_IMAGE_LAYOUT_GENERAL};
    }
    VkDescriptorSetAllocateInfo da{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    da.descriptorPool = pool_;
    da.descriptorSetCount = 1;
    da.pSetLayouts = &genLayout_;
    VkDescriptorSet set;
    VK_TRY(vkAllocateDescriptorSets(dev_.device, &da, &set));
    VkWriteDescriptorSet w[2] = {{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET}, {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET}};
    for (uint32_t k = 0; k < 2; ++k) {
        w[k].dstSet = set;
        w[k].dstBinding = k;
        w[k].descriptorCount = 1;
        w[k].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
        w[k].pImageInfo = &ii[k];
    }
    vkUpdateDescriptorSets(dev_.device, 2, w, 0, nullptr);

    // One submission per surface keeps each one short, so slower cards do not time out.
    for (int s = 0; s < kSurfaces; ++s)
        dev_.submitNow([&](VkCommandBuffer cb) {
            if (s == 0) {
                transition(cb, albedo_, VK_IMAGE_LAYOUT_GENERAL);
                transition(cb, detail_, VK_IMAGE_LAYOUT_GENERAL);
            }
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipe);
            vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, layout, 0, 1, &set, 0, nullptr);
            const PushData p{{s, kTexture, 0, 0}, {}};
            vkCmdPushConstants(cb, layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof p, &p);
            vkCmdDispatch(cb, kTexture / 8, kTexture / 8, 1);
        });
    dev_.submitNow([&](VkCommandBuffer cb) { makeMips(cb, albedo_); makeMips(cb, detail_); });
    for (VkImageView v : views) vkDestroyImageView(dev_.device, v, nullptr);
    vkDestroyPipeline(dev_.device, pipe, nullptr);
    vkDestroyPipelineLayout(dev_.device, layout, nullptr);
}

void Renderer::makeShadowMap() {
    const uint32_t s = static_cast<uint32_t>(set_.shadowSize);
    shadow_ = dev_.image({kDepth, {s, s}, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, 1, kCascades, VK_SAMPLE_COUNT_1_BIT, true, true});
}

void Renderer::makePipelines() {
    PipelineDesc d{CODE(spv_mesh_vert)};
    d.depth = kDepth;
    PipelineDesc sh = d;
    sh.shadow = true;
    sh.compare = VK_COMPARE_OP_LESS_OR_EQUAL;
    sh.cull = VK_CULL_MODE_NONE;
    pShadow_ = dev_.pipeline(sh, layout_);
    d.frag = spv_prepass_frag;
    d.fragSize = sizeof spv_prepass_frag;
    d.colors = {kNormal};
    pDepth_ = dev_.pipeline(d, layout_);
    d.frag = spv_forward_frag;
    d.fragSize = sizeof spv_forward_frag;
    d.colors = {kHdr};
    d.samples = static_cast<VkSampleCountFlagBits>(set_.msaa);
    pOpaque_ = dev_.pipeline(d, layout_);
    d.blend = true;
    d.depthWrite = false;
    pGlass_ = dev_.pipeline(d, layout_);

    PipelineDesc f{CODE(spv_fullscreen_vert)};
    f.mesh = false;
    f.depthWrite = false;
    auto screen = [&](const uint32_t* c, size_t n, VkFormat out, bool add = false) {
        PipelineDesc p = f;
        p.frag = c;
        p.fragSize = n;
        p.colors = {out};
        p.additive = add;
        return dev_.pipeline(p, layout_);
    };
    pSkyLut_ = screen(CODE(spv_skylut_frag), kHdr);
    pAo_ = screen(CODE(spv_ao_frag), kAo);
    pAoBlur_ = screen(CODE(spv_ao_blur_frag), kAo);
    pBloomDown_ = screen(CODE(spv_bloom_frag), kHdr);
    pBloomUp_ = screen(CODE(spv_bloom_frag), kHdr, true);
    pFinal_ = screen(CODE(spv_final_frag), kFinal);
    f.frag = spv_sky_frag;
    f.fragSize = sizeof spv_sky_frag;
    f.colors = {kHdr};
    f.depth = kDepth;                    // drawn at the far plane, only where nothing else is
    f.samples = d.samples;
    pSky_ = dev_.pipeline(f, layout_);
}
void Renderer::dropPipelines() {
    for (VkPipeline* p : {&pShadow_, &pDepth_, &pOpaque_, &pGlass_, &pSky_, &pSkyLut_, &pAo_, &pAoBlur_, &pBloomDown_, &pBloomUp_, &pFinal_}) {
        vkDestroyPipeline(dev_.device, *p, nullptr);
        *p = VK_NULL_HANDLE;
    }
}

void Renderer::makeSwapchain() {
    VkSurfaceCapabilitiesKHR cap;
    VK_TRY(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(dev_.gpu, dev_.surface, &cap));
    int w = 0, h = 0;
    SDL_GetWindowSizeInPixels(window_, &w, &h);
    size_ = cap.currentExtent.width != 0xffffffff ? cap.currentExtent : VkExtent2D{static_cast<uint32_t>(w), static_cast<uint32_t>(h)};
    if (size_.width == 0 || size_.height == 0) return;           // minimised
    uint32_t n = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(dev_.gpu, dev_.surface, &n, nullptr);
    std::vector<VkSurfaceFormatKHR> fs(n);
    vkGetPhysicalDeviceSurfaceFormatsKHR(dev_.gpu, dev_.surface, &n, fs.data());
    VkSurfaceFormatKHR fmt = fs.at(0);
    for (auto& f : fs)
        if (f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR && (f.format == VK_FORMAT_B8G8R8A8_UNORM || f.format == VK_FORMAT_R8G8B8A8_UNORM)) { fmt = f; break; }
    vkGetPhysicalDeviceSurfacePresentModesKHR(dev_.gpu, dev_.surface, &n, nullptr);
    std::vector<VkPresentModeKHR> ms(n);
    vkGetPhysicalDeviceSurfacePresentModesKHR(dev_.gpu, dev_.surface, &n, ms.data());
    VkPresentModeKHR mode = VK_PRESENT_MODE_FIFO_KHR;
    if (!set_.vsync)
        for (VkPresentModeKHR want : {VK_PRESENT_MODE_MAILBOX_KHR, VK_PRESENT_MODE_IMMEDIATE_KHR})
            if (std::find(ms.begin(), ms.end(), want) != ms.end()) { mode = want; break; }
    VkSwapchainCreateInfoKHR c{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    c.surface = dev_.surface;
    c.minImageCount = std::max(3u, cap.minImageCount);
    if (cap.maxImageCount) c.minImageCount = std::min(c.minImageCount, cap.maxImageCount);
    c.imageFormat = fmt.format;
    c.imageColorSpace = fmt.colorSpace;
    c.imageExtent = size_;
    c.imageArrayLayers = 1;
    c.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    c.preTransform = cap.currentTransform;
    c.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    c.presentMode = mode;
    c.clipped = VK_TRUE;
    VK_TRY(vkCreateSwapchainKHR(dev_.device, &c, nullptr, &swapchain_));
    vkGetSwapchainImagesKHR(dev_.device, swapchain_, &n, nullptr);
    swapImages_.resize(n);
    vkGetSwapchainImagesKHR(dev_.device, swapchain_, &n, swapImages_.data());
    rendered_.resize(n);
    VkSemaphoreCreateInfo sc{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    for (auto& s : rendered_) VK_TRY(vkCreateSemaphore(dev_.device, &sc, nullptr, &s));
}
void Renderer::dropSwapchain() {
    for (auto s : rendered_) vkDestroySemaphore(dev_.device, s, nullptr);
    rendered_.clear();
    if (swapchain_) vkDestroySwapchainKHR(dev_.device, swapchain_, nullptr);
    swapchain_ = VK_NULL_HANDLE;
}

VkDescriptorSet Renderer::sourceSet(VkImageView view) {
    VkDescriptorSetAllocateInfo da{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    da.descriptorPool = sourcePool_;
    da.descriptorSetCount = 1;
    da.pSetLayouts = &sourceLayout_;
    VkDescriptorSet s;
    VK_TRY(vkAllocateDescriptorSets(dev_.device, &da, &s));
    const VkDescriptorImageInfo ii{clamp_, view, kRead};
    VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
    w.dstSet = s;
    w.descriptorCount = 1;
    w.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    w.pImageInfo = &ii;
    vkUpdateDescriptorSets(dev_.device, 1, &w, 0, nullptr);
    return s;
}

void Renderer::makeTargets() {
    if (!swapchain_) return;
    render_ = {std::max(64u, static_cast<uint32_t>(static_cast<float>(size_.width) * set_.renderScale)),
               std::max(64u, static_cast<uint32_t>(static_cast<float>(size_.height) * set_.renderScale))};
    constexpr VkImageUsageFlags color = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    constexpr VkImageUsageFlags depth = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    depth_ = dev_.image({kDepth, render_, depth});
    normals_ = dev_.image({kNormal, render_, color});
    ao_ = dev_.image({kAo, render_, color});
    aoRaw_ = dev_.image({kAo, render_, color});
    hdr_ = dev_.image({kHdr, render_, color});
    if (set_.msaa > 1) {
        const auto s = static_cast<VkSampleCountFlagBits>(set_.msaa);
        msColor_ = dev_.image({kHdr, render_, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, 1, 1, s});
        msDepth_ = dev_.image({kDepth, render_, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, 1, 1, s});
    }
    const VkExtent2D half{std::max(1u, render_.width / 2), std::max(1u, render_.height / 2)};
    uint32_t mips = 1;
    while (mips < kBloom && (std::min(half.width, half.height) >> mips) > 4) ++mips;
    bloom_ = dev_.image({kHdr, half, color, mips, 1, VK_SAMPLE_COUNT_1_BIT, false, true});
    final_ = dev_.image({kFinal, size_, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT});
    VK_TRY(vkResetDescriptorPool(dev_.device, sourcePool_, 0));
    hdrSet_ = sourceSet(hdr_.view);
    aoSet_ = sourceSet(aoRaw_.view);
    bloomSets_.clear();
    for (VkImageView v : bloom_.parts) bloomSets_.push_back(sourceSet(v));
    writeSets();
}
void Renderer::dropTargets() {
    for (Image* i : {&depth_, &normals_, &ao_, &aoRaw_, &hdr_, &msColor_, &msDepth_, &bloom_, &final_}) dev_.destroy(*i);
}

void Renderer::writeSets() {
    for (PerFrame& f : frames_) {
        const VkDescriptorBufferInfo bi[2] = {{f.uniform.handle, 0, VK_WHOLE_SIZE}, {f.instances.handle, 0, VK_WHOLE_SIZE}};
        const VkDescriptorImageInfo ii[9] = {{shadowSampler_, shadow_.view, kRead}, {linear_, albedo_.view, kRead}, {linear_, detail_.view, kRead},
                                             {skySampler_, sky_.view, kRead}, {nearest_, depth_.view, kRead}, {nearest_, normals_.view, kRead},
                                             {clamp_, ao_.view, kRead}, {clamp_, hdr_.view, kRead}, {clamp_, bloom_.view, kRead}};
        VkWriteDescriptorSet w[11];
        for (uint32_t i = 0; i < 11; ++i) {
            w[i] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            w[i].dstSet = f.set;
            w[i].dstBinding = i;
            w[i].descriptorCount = 1;
            w[i].descriptorType = i == 0 ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER : i == 1 ? VK_DESCRIPTOR_TYPE_STORAGE_BUFFER : VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            if (i < 2) w[i].pBufferInfo = &bi[i];
            else w[i].pImageInfo = &ii[i - 2];
        }
        vkUpdateDescriptorSets(dev_.device, 11, w, 0, nullptr);
    }
}

void Renderer::apply(const GraphicsSettings& in) {
    GraphicsSettings s = in;
    s.msaa = std::min(s.msaa, maxMsaa());
    if (s == set_) return;
    const GraphicsSettings old = set_;
    set_ = s;
    const bool targets = s.msaa != old.msaa || s.renderScale != old.renderScale, shadow = s.shadowSize != old.shadowSize;
    if (s.vsync != old.vsync) rebuild_ = true;
    if (!targets && !shadow) return;
    vkDeviceWaitIdle(dev_.device);
    if (s.msaa != old.msaa) { dropPipelines(); makePipelines(); }
    if (shadow) { dev_.destroy(shadow_); makeShadowMap(); }
    dropTargets();
    makeTargets();
}

void Renderer::updateSun(glm::vec3 dir) {
    if (glm::distance(dir, sunDir_) < 1e-4f) return;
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
    for (int k = 0; k < 9; ++k) sh_[k] *= spread[k];
    // Like an eye adapting: brighter scenes get a shorter exposure.
    const glm::vec3 grey(0.2126f, 0.7152f, 0.0722f);
    const float up = glm::dot(sh_[0], grey) * 0.282095f + glm::dot(sunColor_, grey) * std::max(dir.y, 0.0f);
    exposure_ = 1.9f / std::pow(std::max(up / pi, 0.02f), 0.80f) * 0.50f;
}

void Renderer::push(VkCommandBuffer cb, glm::ivec4 i, glm::vec4 f) {
    const PushData p{i, f};
    vkCmdPushConstants(cb, layout_, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof p, &p);
}

void Renderer::fullscreen(VkCommandBuffer cb, VkPipeline p, VkImageView target, VkExtent2D size, VkDescriptorSet src, bool load) {
    const auto a = attach(target, kColorOut, load);
    begin(cb, size, &a, nullptr);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, p);
    if (src) vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, layout_, 1, 1, &src, 0, nullptr);
    vkCmdDraw(cb, 3, 1, 0, 0);
    vkCmdEndRendering(cb);
}

void Renderer::drawBatches(VkCommandBuffer cb, const std::vector<Batch>& bs) {
    for (const Batch& b : bs) {
        const MeshRange& r = ranges_[static_cast<int>(b.mesh)];
        vkCmdDrawIndexed(cb, r.indexCount, b.count, r.firstIndex, r.vertexOffset, b.first);
    }
}

void Renderer::draw(const FrameView& v, const std::vector<DrawItem>& items) {
    if (rebuild_ || !swapchain_) {
        vkDeviceWaitIdle(dev_.device);
        dropTargets();
        dropSwapchain();
        makeSwapchain();
        makeTargets();
        rebuild_ = false;
        if (!swapchain_) { SDL_Delay(50); return; }
    }
    PerFrame& f = frames_[static_cast<size_t>(frame_)];
    VK_TRY(vkWaitForFences(dev_.device, 1, &f.fence, VK_TRUE, UINT64_MAX));
    uint32_t image = 0;
    const VkResult got = vkAcquireNextImageKHR(dev_.device, swapchain_, UINT64_MAX, f.acquired, VK_NULL_HANDLE, &image);
    if (got == VK_ERROR_OUT_OF_DATE_KHR) { rebuild_ = true; return; }
    vkCheck(got, "vkAcquireNextImageKHR");
    VK_TRY(vkResetFences(dev_.device, 1, &f.fence));
    frame_ = (frame_ + 1) % kFrames;
    updateSun(v.sunDir);

    // Camera, with depth stored reversed for precision far away.
    const float aspect = static_cast<float>(render_.width) / static_cast<float>(render_.height), focal = 1.0f / std::tan(v.fovY * 0.5f);
    glm::mat4 proj(0.0f);
    proj[0][0] = focal / aspect;
    proj[1][1] = -focal;
    proj[2][3] = -1;
    proj[3][2] = kNear;
    const glm::mat4 view = glm::mat4_cast(glm::inverse(v.camRot)) * glm::translate(glm::mat4(1), -v.camPos);
    GpuFrame g{};
    g.viewProj = proj * view;
    g.invViewProj = glm::inverse(g.viewProj);
    const glm::vec3 fwd = v.camRot * glm::vec3(0, 0, -1);
    g.cam = {v.camPos, kNear};
    g.camFwd = {fwd, 0};
    g.sun = {v.sunDir, 0};
    g.sunColor = {sunColor_, exposure_ * set_.brightness};
    g.screen = {render_.width, render_.height, 1.0f / static_cast<float>(render_.width), 1.0f / static_cast<float>(render_.height)};
    g.opts = {set_.ambientOcclusion ? 1 : 0, set_.bloom, v.time, set_.shadowSize};
    for (int i = 0; i < 9; ++i) g.sh[i] = {sh_[i], 0};

    // Four shadow maps: sharp near the camera, coarser further away.
    const float ends[4] = {7.0f, 20.0f, 55.0f, 150.0f};
    const float tx = std::tan(v.fovY * 0.5f) * aspect, ty = std::tan(v.fovY * 0.5f);
    for (int c = 0; c < kCascades; ++c) {
        const float n = c ? ends[c - 1] * 0.9f : 0.05f, e = ends[c], k = tx * tx + ty * ty;
        float mid = 0.5f * (n + e) * (1 + k);
        if (mid > e) mid = e;
        const float radius = std::ceil(std::sqrt((e - mid) * (e - mid) + e * e * k) * 8.0f) / 8.0f;
        const glm::vec3 center = v.camPos + fwd * mid;
        const float texel = 2 * radius / static_cast<float>(set_.shadowSize);
        glm::mat4 lv = glm::lookAt(v.sunDir * 1.0f, glm::vec3(0), std::abs(v.sunDir.y) > 0.99f ? glm::vec3(0, 0, 1) : glm::vec3(0, 1, 0));
        glm::vec3 lc = glm::vec3(lv * glm::vec4(center, 1));
        lc.x = std::floor(lc.x / texel) * texel;      // moving in whole texels stops edges from crawling
        lc.y = std::floor(lc.y / texel) * texel;
        const glm::mat4 lp = glm::ortho(lc.x - radius, lc.x + radius, lc.y - radius, lc.y + radius, -lc.z - radius - 80.0f, -lc.z + radius + 10.0f);
        g.shadow[c] = lp * lv;
        g.splits[c] = e;
        g.texel[c] = texel;
    }
    std::memcpy(f.uniform.map, &g, sizeof g);

    // Sort objects into batches: all solid ones for shadows, visible ones for the picture, then glass.
    glm::vec4 planes[4];
    const glm::mat4 t = glm::transpose(g.viewProj);
    planes[0] = t[3] + t[0]; planes[1] = t[3] - t[0]; planes[2] = t[3] + t[1]; planes[3] = t[3] - t[1];
    for (auto& p : planes) p /= glm::length(glm::vec3(p));
    auto* out = static_cast<GpuInstance*>(f.instances.map);
    uint32_t used = 0;
    auto write = [&](const DrawItem& d) {
        out[used++] = {{d.rot.x, d.rot.y, d.rot.z, d.rot.w}, {d.pos, d.bevel}, {d.size, d.surface}, {d.tint, d.metallic}, {d.roughness, d.offset, d.glow, 0}};
    };
    auto visible = [&](const DrawItem& d) {
        const float r = glm::length(d.size) * 0.5f;
        for (const auto& p : planes) if (glm::dot(glm::vec3(p), d.pos) + p.w < -r) return false;
        return true;
    };
    std::vector<Batch> casters, solid, glass;
    std::vector<const DrawItem*> clear;
    stats_ = {0, static_cast<int>(items.size())};
    for (int pass = 0; pass < 2; ++pass)
        for (int m = 0; m < static_cast<int>(MeshId::Count); ++m) {
            const uint32_t first = used;
            for (const DrawItem& d : items) {
                if (static_cast<int>(d.mesh) != m || d.glass || used >= kMaxItems) continue;
                if (pass == 0 || visible(d)) write(d);
            }
            if (used > first) (pass ? solid : casters).push_back({static_cast<MeshId>(m), first, used - first});
            if (pass) stats_.drawn += static_cast<int>(used - first);
        }
    for (const DrawItem& d : items) if (d.glass && visible(d)) clear.push_back(&d);
    std::sort(clear.begin(), clear.end(), [&](auto* a, auto* b) { return glm::distance(a->pos, v.camPos) > glm::distance(b->pos, v.camPos); });
    for (const DrawItem* d : clear) {
        if (used >= kMaxItems) break;
        glass.push_back({d->mesh, used, 1});
        write(*d);
        ++stats_.drawn;
    }

    VK_TRY(vkResetCommandPool(dev_.device, f.pool, 0));
    VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    VK_TRY(vkBeginCommandBuffer(f.cb, &bi));
    const VkCommandBuffer cb = f.cb;
    const VkDeviceSize zero = 0;
    vkCmdBindVertexBuffers(cb, 0, 1, &vertices_.handle, &zero);
    vkCmdBindIndexBuffer(cb, indices_.handle, 0, VK_INDEX_TYPE_UINT32);
    vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, layout_, 0, 1, &f.set, 0, nullptr);
    push(cb, {-1, 0, 0, 0});
    // Each target starts from scratch every frame.
    for (Image* i : {&depth_, &normals_, &ao_, &aoRaw_, &hdr_, &msColor_, &msDepth_, &bloom_, &final_, &shadow_}) i->layout = VK_IMAGE_LAYOUT_UNDEFINED;

    if (skyDirty_) {
        sky_.layout = VK_IMAGE_LAYOUT_UNDEFINED;
        transition(cb, sky_, kColorOut);
        fullscreen(cb, pSkyLut_, sky_.parts[0], sky_.size);
        makeMips(cb, sky_);
        skyDirty_ = false;
    }

    transition(cb, shadow_, kDepthOut);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pShadow_);
    for (int c = 0; c < kCascades; ++c) {
        VkClearValue far{};
        far.depthStencil.depth = 1;
        const auto a = attach(shadow_.parts[static_cast<size_t>(c)], kDepthOut, false, far);
        begin(cb, shadow_.size, nullptr, &a);
        push(cb, {c, 0, 0, 0});
        if (v.sunDir.y > -0.05f) drawBatches(cb, casters);
        vkCmdEndRendering(cb);
    }
    transition(cb, shadow_, kRead);
    push(cb, {-1, 0, 0, 0});

    transition(cb, depth_, kDepthOut);
    transition(cb, normals_, kColorOut);
    {
        const auto a = attach(normals_.view, kColorOut, false), d = attach(depth_.view, kDepthOut, false);
        begin(cb, render_, &a, &d);
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pDepth_);
        drawBatches(cb, solid);
        vkCmdEndRendering(cb);
    }
    transition(cb, depth_, kRead);
    transition(cb, normals_, kRead);
    transition(cb, aoRaw_, kColorOut);
    transition(cb, ao_, kColorOut);
    if (set_.ambientOcclusion) {
        fullscreen(cb, pAo_, aoRaw_.view, render_);
        transition(cb, aoRaw_, kRead);
        fullscreen(cb, pAoBlur_, ao_.view, render_, aoSet_);
    }
    transition(cb, ao_, kRead);

    const bool ms = set_.msaa > 1;
    transition(cb, hdr_, kColorOut);
    if (ms) { transition(cb, msColor_, kColorOut); transition(cb, msDepth_, kDepthOut); }
    else transition(cb, depth_, kDepthOut);
    {
        auto a = attach(ms ? msColor_.view : hdr_.view, kColorOut, false);
        if (ms) {
            a.resolveMode = VK_RESOLVE_MODE_AVERAGE_BIT;
            a.resolveImageView = hdr_.view;
            a.resolveImageLayout = kColorOut;
            a.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        }
        const auto d = attach(ms ? msDepth_.view : depth_.view, kDepthOut, !ms);
        begin(cb, render_, &a, &d);
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pOpaque_);
        drawBatches(cb, solid);
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pSky_);
        vkCmdDraw(cb, 3, 1, 0, 0);
        if (!glass.empty()) {
            push(cb, {-1, 1, 0, 0});
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pGlass_);
            drawBatches(cb, glass);
        }
        vkCmdEndRendering(cb);
    }
    transition(cb, hdr_, kRead);

    // Bloom: shrink the picture step by step, then blend the blurred copies back up.
    auto level = [&](uint32_t m) { return VkExtent2D{std::max(1u, bloom_.size.width >> m), std::max(1u, bloom_.size.height >> m)}; };
    auto mip = [&](uint32_t m, VkImageLayout from, VkImageLayout to) { transition(cb, bloom_.handle, from, to, VK_IMAGE_ASPECT_COLOR_BIT, m, 1); };
    push(cb, {0, 0, 0, 0});
    for (uint32_t m = 0; m < bloom_.mips; ++m) {
        mip(m, VK_IMAGE_LAYOUT_UNDEFINED, kColorOut);
        fullscreen(cb, pBloomDown_, bloom_.parts[m], level(m), m ? bloomSets_[m - 1] : hdrSet_);
        mip(m, kColorOut, kRead);
    }
    push(cb, {1, 0, 0, 0});
    for (uint32_t m = bloom_.mips - 1; m > 0; --m) {
        mip(m - 1, kRead, kColorOut);
        fullscreen(cb, pBloomUp_, bloom_.parts[m - 1], level(m - 1), bloomSets_[m], true);
        mip(m - 1, kColorOut, kRead);
    }

    transition(cb, final_, kColorOut);
    fullscreen(cb, pFinal_, final_.view, size_);
    {
        const auto a = attach(final_.view, kColorOut, true);
        begin(cb, size_, &a, nullptr);
        ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), cb);
        vkCmdEndRendering(cb);
    }
    transition(cb, final_, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    const bool shot = !shotPath_.empty();
    if (shot) {
        dev_.destroy(shot_);
        shot_ = dev_.buffer(VkDeviceSize{4} * size_.width * size_.height, VK_BUFFER_USAGE_TRANSFER_DST_BIT, true);
        VkBufferImageCopy r{};
        r.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        r.imageExtent = {size_.width, size_.height, 1};
        vkCmdCopyImageToBuffer(cb, final_.handle, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, shot_.handle, 1, &r);
    }
    transition(cb, swapImages_[image], VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT);
    VkImageBlit blit{};
    blit.srcSubresource = blit.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    blit.srcOffsets[1] = blit.dstOffsets[1] = {static_cast<int32_t>(size_.width), static_cast<int32_t>(size_.height), 1};
    vkCmdBlitImage(cb, final_.handle, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, swapImages_[image], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit, VK_FILTER_NEAREST);
    transition(cb, swapImages_[image], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_IMAGE_ASPECT_COLOR_BIT);
    VK_TRY(vkEndCommandBuffer(cb));

    VkCommandBufferSubmitInfo ci{VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO};
    ci.commandBuffer = cb;
    VkSemaphoreSubmitInfo wait{VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO}, done{VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO};
    wait.semaphore = f.acquired;
    wait.stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    done.semaphore = rendered_[image];
    done.stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    VkSubmitInfo2 s{VK_STRUCTURE_TYPE_SUBMIT_INFO_2};
    s.waitSemaphoreInfoCount = s.commandBufferInfoCount = s.signalSemaphoreInfoCount = 1;
    s.pWaitSemaphoreInfos = &wait;
    s.pCommandBufferInfos = &ci;
    s.pSignalSemaphoreInfos = &done;
    VK_TRY(vkQueueSubmit2(dev_.queue, 1, &s, f.fence));
    VkPresentInfoKHR p{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    p.waitSemaphoreCount = 1;
    p.pWaitSemaphores = &rendered_[image];
    p.swapchainCount = 1;
    p.pSwapchains = &swapchain_;
    p.pImageIndices = &image;
    const VkResult pr = vkQueuePresentKHR(dev_.queue, &p);
    if (pr == VK_ERROR_OUT_OF_DATE_KHR || pr == VK_SUBOPTIMAL_KHR) rebuild_ = true;
    else vkCheck(pr, "vkQueuePresentKHR");
    if (shot) saveShot();
}

void Renderer::saveShot() {
    vkDeviceWaitIdle(dev_.device);
    auto* px = static_cast<uint8_t*>(shot_.map);
    for (size_t i = 3; i < shot_.size; i += 4) px[i] = 255;
    if (!stbi_write_png(shotPath_.c_str(), static_cast<int>(size_.width), static_cast<int>(size_.height), 4, px, static_cast<int>(size_.width) * 4))
        SDL_Log("Could not save %s", shotPath_.c_str());
    shotPath_.clear();
}
} // namespace fr
