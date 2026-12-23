#include "render/vk.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <algorithm>
#include <cstring>

namespace fr {

void vkCheck(VkResult r, const char* what) {
    if (r < 0) throw std::runtime_error(std::string("Graphics error ") + std::to_string(r) + " in " + what);
}

static VKAPI_ATTR VkBool32 VKAPI_CALL onMessage(VkDebugUtilsMessageSeverityFlagBitsEXT, VkDebugUtilsMessageTypeFlagsEXT,
                                                const VkDebugUtilsMessengerCallbackDataEXT* d, void* user) {
    ++static_cast<Device*>(user)->validationMessages;
    SDL_Log("[vulkan] %s", d->pMessage);
    return VK_FALSE;
}

Device::Device(SDL_Window* window, bool validate) {
    auto loader = reinterpret_cast<PFN_vkGetInstanceProcAddr>(SDL_Vulkan_GetVkGetInstanceProcAddr());
    if (!loader) throw std::runtime_error("Vulkan was not found. Please update your graphics driver.");
    volkInitializeCustom(loader);
    if (volkGetInstanceVersion() < VK_API_VERSION_1_3)
        throw std::runtime_error("This PC's graphics driver does not support Vulkan 1.3. Please update it.");

    uint32_t n = 0;
    const char* const* need = SDL_Vulkan_GetInstanceExtensions(&n);
    std::vector<const char*> ext(need, need + n), layers;
    if (validate) {
        uint32_t c = 0;
        vkEnumerateInstanceLayerProperties(&c, nullptr);
        std::vector<VkLayerProperties> l(c);
        vkEnumerateInstanceLayerProperties(&c, l.data());
        for (auto& p : l) if (!std::strcmp(p.layerName, "VK_LAYER_KHRONOS_validation")) layers.push_back("VK_LAYER_KHRONOS_validation");
        if (layers.empty()) SDL_Log("Validation requested, but the validation layer is not installed.");
        else ext.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
    }
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.pApplicationName = "FRACTURE";
    app.apiVersion = VK_API_VERSION_1_3;
    VkInstanceCreateInfo ic{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ic.pApplicationInfo = &app;
    ic.enabledExtensionCount = static_cast<uint32_t>(ext.size());
    ic.ppEnabledExtensionNames = ext.data();
    ic.enabledLayerCount = static_cast<uint32_t>(layers.size());
    ic.ppEnabledLayerNames = layers.data();
    VK_TRY(vkCreateInstance(&ic, nullptr, &instance));
    volkLoadInstance(instance);
    if (!layers.empty()) {
        VkDebugUtilsMessengerCreateInfoEXT m{VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};
        m.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
        m.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT;
        m.pfnUserCallback = onMessage;
        m.pUserData = this;
        vkCreateDebugUtilsMessengerEXT(instance, &m, nullptr, &messenger_);
    }
    if (!SDL_Vulkan_CreateSurface(window, instance, nullptr, &surface)) throw std::runtime_error(SDL_GetError());

    // Pick the fastest suitable card: a dedicated one beats one built into the processor.
    uint32_t count = 0;
    vkEnumeratePhysicalDevices(instance, &count, nullptr);
    std::vector<VkPhysicalDevice> gpus(count);
    vkEnumeratePhysicalDevices(instance, &count, gpus.data());
    int best = -1;
    for (VkPhysicalDevice g : gpus) {
        VkPhysicalDeviceProperties p;
        vkGetPhysicalDeviceProperties(g, &p);
        if (p.apiVersion < VK_API_VERSION_1_3) continue;
        VkPhysicalDeviceVulkan13Features f13{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
        VkPhysicalDeviceFeatures2 f2{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &f13};
        vkGetPhysicalDeviceFeatures2(g, &f2);
        if (!f13.dynamicRendering || !f13.synchronization2 || !f2.features.depthClamp || !f2.features.samplerAnisotropy) continue;
        uint32_t qc = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(g, &qc, nullptr);
        std::vector<VkQueueFamilyProperties> qs(qc);
        vkGetPhysicalDeviceQueueFamilyProperties(g, &qc, qs.data());
        for (uint32_t i = 0; i < qc; ++i) {
            VkBool32 present = VK_FALSE;
            vkGetPhysicalDeviceSurfaceSupportKHR(g, i, surface, &present);
            constexpr VkQueueFlags want = VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT;
            if (!present || (qs[i].queueFlags & want) != want) continue;
            const int score = p.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 3
                            : p.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 2 : 1;
            if (score > best) { best = score; gpu = g; family = i; props = p; }
            break;
        }
    }
    if (!gpu) throw std::runtime_error("No graphics card with Vulkan 1.3 was found. Please update your graphics driver.");
    sampleCounts = props.limits.framebufferColorSampleCounts & props.limits.framebufferDepthSampleCounts;

    const float prio = 1;
    VkDeviceQueueCreateInfo q{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    q.queueFamilyIndex = family;
    q.queueCount = 1;
    q.pQueuePriorities = &prio;
    VkPhysicalDeviceVulkan13Features f13{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
    f13.dynamicRendering = f13.synchronization2 = VK_TRUE;
    VkPhysicalDeviceFeatures2 f2{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &f13};
    f2.features.samplerAnisotropy = f2.features.depthClamp = VK_TRUE;
    const char* devExt[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
    VkDeviceCreateInfo dc{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, &f2};
    dc.queueCreateInfoCount = 1;
    dc.pQueueCreateInfos = &q;
    dc.enabledExtensionCount = 1;
    dc.ppEnabledExtensionNames = devExt;
    VK_TRY(vkCreateDevice(gpu, &dc, nullptr, &device));
    volkLoadDevice(device);
    vkGetDeviceQueue(device, family, 0, &queue);

    VmaVulkanFunctions vf{};
    vf.vkGetInstanceProcAddr = vkGetInstanceProcAddr;
    vf.vkGetDeviceProcAddr = vkGetDeviceProcAddr;
    VmaAllocatorCreateInfo ac{};
    ac.instance = instance;
    ac.physicalDevice = gpu;
    ac.device = device;
    ac.vulkanApiVersion = VK_API_VERSION_1_3;
    ac.pVulkanFunctions = &vf;
    VK_TRY(vmaCreateAllocator(&ac, &vma));

    VkCommandPoolCreateInfo pc{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    pc.queueFamilyIndex = family;
    pc.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
    VK_TRY(vkCreateCommandPool(device, &pc, nullptr, &pool_));
}

Device::~Device() {
    for (VkSampler s : samplers_) vkDestroySampler(device, s, nullptr);
    vkDestroyCommandPool(device, pool_, nullptr);
    vmaDestroyAllocator(vma);
    vkDestroyDevice(device, nullptr);
    vkDestroySurfaceKHR(instance, surface, nullptr);
    if (messenger_) vkDestroyDebugUtilsMessengerEXT(instance, messenger_, nullptr);
    vkDestroyInstance(instance, nullptr);
}

Buffer Device::buffer(VkDeviceSize size, VkBufferUsageFlags usage, bool cpu) {
    Buffer b;
    b.size = size;
    VkBufferCreateInfo c{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    c.size = size;
    c.usage = usage | (cpu ? 0u : static_cast<uint32_t>(VK_BUFFER_USAGE_TRANSFER_DST_BIT));
    VmaAllocationCreateInfo a{};
    a.usage = VMA_MEMORY_USAGE_AUTO;
    if (cpu) a.flags = VMA_ALLOCATION_CREATE_MAPPED_BIT | VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT;
    if (cpu) a.requiredFlags = VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    VmaAllocationInfo info{};
    VK_TRY(vmaCreateBuffer(vma, &c, &a, &b.handle, &b.mem, &info));
    b.map = info.pMappedData;
    return b;
}

Image Device::image(const ImageDesc& d) {
    Image im;
    im.format = d.format;
    im.size = d.size;
    im.mips = d.mips;
    im.layers = d.layers;
    VkImageCreateInfo c{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    c.imageType = VK_IMAGE_TYPE_2D;
    c.format = d.format;
    c.extent = {d.size.width, d.size.height, 1};
    c.mipLevels = d.mips;
    c.arrayLayers = d.layers;
    c.samples = d.samples;
    c.usage = d.usage;
    VmaAllocationCreateInfo a{};
    a.usage = VMA_MEMORY_USAGE_AUTO;
    VK_TRY(vmaCreateImage(vma, &c, &a, &im.handle, &im.mem, nullptr));
    VkImageViewCreateInfo v{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    v.image = im.handle;
    v.format = d.format;
    v.viewType = d.array ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D;
    const VkImageAspectFlags aspect = im.depth() ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
    v.subresourceRange = {aspect, 0, d.mips, 0, d.layers};
    VK_TRY(vkCreateImageView(device, &v, nullptr, &im.view));
    if (d.splitViews) {
        v.viewType = VK_IMAGE_VIEW_TYPE_2D;
        const uint32_t n = d.array ? d.layers : d.mips;
        for (uint32_t i = 0; i < n; ++i) {
            v.subresourceRange = {aspect, d.array ? 0 : i, 1, d.array ? i : 0, 1};
            VK_TRY(vkCreateImageView(device, &v, nullptr, &im.parts.emplace_back()));
        }
    }
    return im;
}

void Device::destroy(Buffer& b) {
    if (b.handle) vmaDestroyBuffer(vma, b.handle, b.mem);
    b = {};
}
void Device::destroy(Image& i) {
    for (VkImageView v : i.parts) vkDestroyImageView(device, v, nullptr);
    if (i.view) vkDestroyImageView(device, i.view, nullptr);
    if (i.handle) vmaDestroyImage(vma, i.handle, i.mem);
    i = {};
}

void Device::submitNow(const std::function<void(VkCommandBuffer)>& f) {
    VkCommandBufferAllocateInfo a{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    a.commandPool = pool_;
    a.commandBufferCount = 1;
    VkCommandBuffer cb;
    VK_TRY(vkAllocateCommandBuffers(device, &a, &cb));
    VkCommandBufferBeginInfo b{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    b.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    VK_TRY(vkBeginCommandBuffer(cb, &b));
    f(cb);
    VK_TRY(vkEndCommandBuffer(cb));
    VkCommandBufferSubmitInfo ci{VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO};
    ci.commandBuffer = cb;
    VkSubmitInfo2 s{VK_STRUCTURE_TYPE_SUBMIT_INFO_2};
    s.commandBufferInfoCount = 1;
    s.pCommandBufferInfos = &ci;
    VK_TRY(vkQueueSubmit2(queue, 1, &s, VK_NULL_HANDLE));
    VK_TRY(vkQueueWaitIdle(queue));
    vkFreeCommandBuffers(device, pool_, 1, &cb);
}

void Device::upload(Buffer& dst, const void* data, VkDeviceSize size) {
    Buffer s = buffer(size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true);
    std::memcpy(s.map, data, size);
    submitNow([&](VkCommandBuffer cb) {
        VkBufferCopy r{0, 0, size};
        vkCmdCopyBuffer(cb, s.handle, dst.handle, 1, &r);
    });
    destroy(s);
}

VkShaderModule Device::shader(const uint32_t* code, size_t bytes) {
    VkShaderModuleCreateInfo c{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    c.codeSize = bytes;
    c.pCode = code;
    VkShaderModule m;
    VK_TRY(vkCreateShaderModule(device, &c, nullptr, &m));
    return m;
}

VkSampler Device::sampler(VkFilter filter, VkSamplerAddressMode mode, float aniso, bool compare) {
    VkSamplerCreateInfo c{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    c.magFilter = c.minFilter = filter;
    c.mipmapMode = filter == VK_FILTER_LINEAR ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
    c.addressModeU = c.addressModeV = c.addressModeW = mode;
    c.maxLod = VK_LOD_CLAMP_NONE;
    c.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
    if (aniso > 1) { c.anisotropyEnable = VK_TRUE; c.maxAnisotropy = std::min(aniso, props.limits.maxSamplerAnisotropy); }
    if (compare) { c.compareEnable = VK_TRUE; c.compareOp = VK_COMPARE_OP_LESS_OR_EQUAL; }
    VkSampler s;
    VK_TRY(vkCreateSampler(device, &c, nullptr, &s));
    samplers_.push_back(s);
    return s;
}

VkPipeline Device::pipeline(const PipelineDesc& d, VkPipelineLayout layout) {
    VkShaderModule vs = shader(d.vert, d.vertSize), fs = d.frag ? shader(d.frag, d.fragSize) : VK_NULL_HANDLE;
    VkPipelineShaderStageCreateInfo st[2] = {{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO}, {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO}};
    st[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    st[0].module = vs;
    st[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    st[1].module = fs;
    st[0].pName = st[1].pName = "main";
    VkVertexInputBindingDescription vb{0, 24, VK_VERTEX_INPUT_RATE_VERTEX};
    VkVertexInputAttributeDescription va[2] = {{0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0}, {1, 0, VK_FORMAT_R32G32B32_SFLOAT, 12}};
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    if (d.mesh) { vi.vertexBindingDescriptionCount = 1; vi.pVertexBindingDescriptions = &vb; vi.vertexAttributeDescriptionCount = 2; vi.pVertexAttributeDescriptions = va; }
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    vp.viewportCount = vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rs.cullMode = d.mesh ? d.cull : static_cast<VkCullModeFlags>(VK_CULL_MODE_NONE);
    rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rs.lineWidth = 1;
    if (d.shadow) { rs.depthClampEnable = VK_TRUE; rs.depthBiasEnable = VK_TRUE; rs.depthBiasConstantFactor = 1.5f; rs.depthBiasSlopeFactor = 2.0f; }
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    ms.rasterizationSamples = d.samples;
    VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    ds.depthTestEnable = d.depth != VK_FORMAT_UNDEFINED;
    ds.depthWriteEnable = d.depthWrite;
    ds.depthCompareOp = d.compare;
    std::vector<VkPipelineColorBlendAttachmentState> att(d.colors.size());
    for (auto& a : att) {
        a.colorWriteMask = 0xf;
        if (d.additive || d.blend) {
            a.blendEnable = VK_TRUE;
            a.srcColorBlendFactor = a.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            a.dstColorBlendFactor = a.dstAlphaBlendFactor = d.additive ? VK_BLEND_FACTOR_ONE : VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        }
    }
    VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    cb.attachmentCount = static_cast<uint32_t>(att.size());
    cb.pAttachments = att.data();
    const VkDynamicState dyn[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dy{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dy.dynamicStateCount = 2;
    dy.pDynamicStates = dyn;
    VkPipelineRenderingCreateInfo ri{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
    ri.colorAttachmentCount = static_cast<uint32_t>(d.colors.size());
    ri.pColorAttachmentFormats = d.colors.data();
    ri.depthAttachmentFormat = d.depth;
    VkGraphicsPipelineCreateInfo c{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, &ri};
    c.stageCount = fs ? 2 : 1;
    c.pStages = st;
    c.pVertexInputState = &vi;
    c.pInputAssemblyState = &ia;
    c.pViewportState = &vp;
    c.pRasterizationState = &rs;
    c.pMultisampleState = &ms;
    c.pDepthStencilState = &ds;
    c.pColorBlendState = &cb;
    c.pDynamicState = &dy;
    c.layout = layout;
    VkPipeline p;
    const VkResult r = vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &c, nullptr, &p);
    vkDestroyShaderModule(device, vs, nullptr);
    if (fs) vkDestroyShaderModule(device, fs, nullptr);
    vkCheck(r, "vkCreateGraphicsPipelines");
    return p;
}

void transition(VkCommandBuffer cb, VkImage img, VkImageLayout from, VkImageLayout to, VkImageAspectFlags aspect, uint32_t mip, uint32_t mips) {
    VkImageMemoryBarrier2 b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
    b.srcStageMask = b.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    b.srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT;
    b.dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT;
    b.oldLayout = from;
    b.newLayout = to;
    b.image = img;
    b.subresourceRange = {aspect, mip, mips, 0, VK_REMAINING_ARRAY_LAYERS};
    VkDependencyInfo d{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
    d.imageMemoryBarrierCount = 1;
    d.pImageMemoryBarriers = &b;
    vkCmdPipelineBarrier2(cb, &d);
}
void transition(VkCommandBuffer cb, Image& i, VkImageLayout to) {
    transition(cb, i.handle, i.layout, to, i.depth() ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT);
    i.layout = to;
}

void makeMips(VkCommandBuffer cb, Image& i) {
    transition(cb, i, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    int w = static_cast<int>(i.size.width), h = static_cast<int>(i.size.height);
    for (uint32_t m = 0; m < i.mips; ++m) {
        transition(cb, i.handle, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT, m, 1);
        if (m + 1 == i.mips) break;
        const int nw = std::max(1, w / 2), nh = std::max(1, h / 2);
        VkImageBlit b{};
        b.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, m, 0, i.layers};
        b.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, m + 1, 0, i.layers};
        b.srcOffsets[1] = {w, h, 1};
        b.dstOffsets[1] = {nw, nh, 1};
        vkCmdBlitImage(cb, i.handle, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, i.handle, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &b, VK_FILTER_LINEAR);
        w = nw;
        h = nh;
    }
    i.layout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    transition(cb, i, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
}
} // namespace fr
