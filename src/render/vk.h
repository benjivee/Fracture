#pragma once
// Thin helpers around Vulkan: device start-up, memory, images, pipelines.
#include <volk.h>
#include <vk_mem_alloc.h>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

struct SDL_Window;

namespace fr {

void vkCheck(VkResult r, const char* what);
#define VK_TRY(x) ::fr::vkCheck((x), #x)

struct Buffer {
    VkBuffer handle = VK_NULL_HANDLE;
    VmaAllocation mem = nullptr;
    void* map = nullptr;
    VkDeviceSize size = 0;
};
struct Image {
    VkImage handle = VK_NULL_HANDLE;
    VmaAllocation mem = nullptr;
    VkImageView view = VK_NULL_HANDLE;           // every layer and mip
    std::vector<VkImageView> parts;              // one per layer, or one per mip, for rendering into
    VkFormat format = VK_FORMAT_UNDEFINED;
    VkExtent2D size{};
    uint32_t mips = 1, layers = 1;
    VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
    bool depth() const { return format == VK_FORMAT_D32_SFLOAT; }
};
struct ImageDesc {
    VkFormat format;
    VkExtent2D size;
    VkImageUsageFlags usage;
    uint32_t mips = 1, layers = 1;
    VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
    bool array = false;
    bool splitViews = false;
};

struct PipelineDesc {
    const uint32_t* vert; size_t vertSize;
    const uint32_t* frag = nullptr; size_t fragSize = 0;
    std::vector<VkFormat> colors;
    VkFormat depth = VK_FORMAT_UNDEFINED;
    VkCompareOp compare = VK_COMPARE_OP_GREATER_OR_EQUAL;
    bool depthWrite = true, mesh = true, shadow = false, additive = false, blend = false;
    VkCullModeFlags cull = VK_CULL_MODE_BACK_BIT;
    VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
};

class Device {
public:
    Device(SDL_Window* window, bool validate);
    ~Device();
    Device(const Device&) = delete;
    Device& operator=(const Device&) = delete;

    Buffer buffer(VkDeviceSize size, VkBufferUsageFlags usage, bool cpuVisible);
    Image image(const ImageDesc& d);
    void destroy(Buffer& b);
    void destroy(Image& i);
    void upload(Buffer& dst, const void* data, VkDeviceSize size);
    void submitNow(const std::function<void(VkCommandBuffer)>& f);
    VkShaderModule shader(const uint32_t* code, size_t bytes);
    VkPipeline pipeline(const PipelineDesc& d, VkPipelineLayout layout);
    VkSampler sampler(VkFilter filter, VkSamplerAddressMode mode, float anisotropy = 0, bool compare = false);

    VkInstance instance = VK_NULL_HANDLE;
    VkPhysicalDevice gpu = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    VkQueue queue = VK_NULL_HANDLE;
    uint32_t family = 0;
    VmaAllocator vma = nullptr;
    VkPhysicalDeviceProperties props{};
    VkSampleCountFlags sampleCounts = 0;
    int validationMessages = 0;

private:
    VkDebugUtilsMessengerEXT messenger_ = VK_NULL_HANDLE;
    VkCommandPool pool_ = VK_NULL_HANDLE;
    std::vector<VkSampler> samplers_;
};

// Moves an image between uses. Simple full barriers keep the frame easy to reason about.
void transition(VkCommandBuffer cb, Image& img, VkImageLayout to);
void transition(VkCommandBuffer cb, VkImage img, VkImageLayout from, VkImageLayout to, VkImageAspectFlags aspect,
                uint32_t mip = 0, uint32_t mips = VK_REMAINING_MIP_LEVELS);
void makeMips(VkCommandBuffer cb, Image& img);   // leaves the image ready for sampling
} // namespace fr
