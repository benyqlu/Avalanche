#pragma once

#include <deque>

#include "Buffers.h"
#include "Renderer/Texture.h"

class DescriptorSetWriter
{
public:
    DescriptorSetWriter() = default;
    void SetCombinedImageSampler(uint32_t binding, const Texture* texture, vk::Sampler sampler);
    void SetSampledImage(uint32_t binding, const Texture* texture);
    void SetSampler(uint32_t binding, vk::Sampler sampler);
    void SetUniformBuffer(uint32_t binding, const Buffer* buffer);

    void Write(vk::DescriptorSet set);
    void Clear();

private:
    void AddImageWrite(uint32_t binding, vk::DescriptorType type, const vk::DescriptorImageInfo& info);

    std::deque<vk::DescriptorBufferInfo> m_BufferInfos;
    std::deque<vk::DescriptorImageInfo> m_ImageInfos;
    std::vector<vk::WriteDescriptorSet> m_Writes;
};
