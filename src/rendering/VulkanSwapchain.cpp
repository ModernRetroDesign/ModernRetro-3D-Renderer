#include "VulkanRenderer.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <limits>
#include <stdexcept>

namespace mrr {

bool VulkanRenderer::rebuildSwapchain() {
    int width = 0, height = 0;
    if (!SDL_GetWindowSizeInPixels(&window_, &width, &height)) {
        throw std::runtime_error(std::string("Reading drawable size: ") + SDL_GetError());
    }
    if ((SDL_GetWindowFlags(&window_) & SDL_WINDOW_MINIMIZED) || width <= 0 || height <= 0) { return false; }

    VkSurfaceCapabilitiesKHR caps{};
    vkCheck(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical_, surface_, &caps), "Reading surface capabilities");
    auto extent = caps.currentExtent;
    if (extent.width == std::numeric_limits<std::uint32_t>::max()) {
        extent.width = std::clamp(static_cast<std::uint32_t>(width), caps.minImageExtent.width, caps.maxImageExtent.width);
        extent.height = std::clamp(static_cast<std::uint32_t>(height), caps.minImageExtent.height, caps.maxImageExtent.height);
    }
    if (!extent.width || !extent.height) { return false; }

    auto count = std::max(caps.minImageCount + 1, 2U);
    if (caps.maxImageCount) { count = std::min(count, caps.maxImageCount); }
    constexpr VkCompositeAlphaFlagBitsKHR alphaModes[]{VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
        VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR, VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
        VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR};
    const auto alpha = std::ranges::find_if(alphaModes, [&](auto mode) { return caps.supportedCompositeAlpha & mode; });
    if (alpha == std::end(alphaModes)) { throw std::runtime_error("Surface has no supported composite alpha mode"); }

    // The device must finish presentation too before per-image semaphores are destroyed.
    vkCheck(vkDeviceWaitIdle(device_), "Waiting for swapchain recreation");
    destroySwapchain();
    extent_ = extent;
    VkSwapchainCreateInfoKHR info{};
    info.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    info.surface = surface_;
    info.minImageCount = count;
    info.imageFormat = surfaceFormat_.format;
    info.imageColorSpace = surfaceFormat_.colorSpace;
    info.imageExtent = extent_;
    info.imageArrayLayers = 1;
    info.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    captureSupported_ = (caps.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_SRC_BIT) != 0;
    if (captureSupported_) { info.imageUsage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT; }
    info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    info.preTransform = caps.currentTransform;
    info.compositeAlpha = *alpha;
    info.presentMode = VK_PRESENT_MODE_FIFO_KHR;
    info.clipped = VK_TRUE;
    const auto created = vkCreateSwapchainKHR(device_, &info, nullptr, &swapchain_);
    if (created == VK_ERROR_OUT_OF_DATE_KHR) { return false; }
    vkCheck(created, "Creating swapchain");
    vkCheck(vkGetSwapchainImagesKHR(device_, swapchain_, &count, nullptr), "Counting swapchain images");
    std::vector<VkImage> images(count);
    vkCheck(vkGetSwapchainImagesKHR(device_, swapchain_, &count, images.data()), "Reading swapchain images");
    swapImages_.resize(count);
    makeImage(swapDepth_, extent_, depthFormat_, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT);

    VkSemaphoreCreateInfo semaphore{};
    semaphore.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    for (std::uint32_t i = 0; i < count; ++i) {
        auto& image = swapImages_[i];
        image.image = images[i];
        image.colorView = makeImageView(images[i], surfaceFormat_.format, VK_IMAGE_ASPECT_COLOR_BIT);
        const VkImageView attachments[]{image.colorView, swapDepth_.view};
        VkFramebufferCreateInfo framebuffer{};
        framebuffer.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        framebuffer.renderPass = renderPass_;
        framebuffer.attachmentCount = 2;
        framebuffer.pAttachments = attachments;
        framebuffer.width = extent_.width;
        framebuffer.height = extent_.height;
        framebuffer.layers = 1;
        vkCheck(vkCreateFramebuffer(device_, &framebuffer, nullptr, &image.framebuffer), "Creating framebuffer");
        // Reacquiring this image proves presentation consumed its previous signal.
        vkCheck(vkCreateSemaphore(device_, &semaphore, nullptr, &image.rendered), "Creating presentation semaphore");
    }
    resizePending_ = false;
    observeDisplayOutput();
    return true;
}

void VulkanRenderer::destroySwapchain() noexcept {
    for (auto& image : swapImages_) {
        vkDestroyFramebuffer(device_, image.framebuffer, nullptr);
        vkDestroyImageView(device_, image.colorView, nullptr);
        vkDestroySemaphore(device_, image.rendered, nullptr);
    }
    swapImages_.clear();
    destroyImage(swapDepth_);
    vkDestroySwapchainKHR(device_, swapchain_, nullptr);
    swapchain_ = {};
}

VkImageView VulkanRenderer::makeImageView(VkImage image, VkFormat format, VkImageAspectFlags aspect,unsigned mipLevels) const {
    VkImageView result{};
    VkImageViewCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    info.image = image;
    info.viewType = VK_IMAGE_VIEW_TYPE_2D;
    info.format = format;
    info.subresourceRange = {aspect, 0, mipLevels, 0, 1};
    vkCheck(vkCreateImageView(device_, &info, nullptr, &result), "Creating image view");
    return result;
}

}  // namespace mrr
