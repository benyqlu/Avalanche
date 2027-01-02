#include "DescriptorSetWriter.h"

#include "Renderer/Context.h"

void DescriptorSetWriter::SetCombinedImageSampler(uint32_t binding, const Texture* texture, vk::Sampler sampler)
{
    AddImageWrite(binding, vk::DescriptorType::eCombinedImageSampler,
                  {sampler, texture->GetView(), vk::ImageLayout::eShaderReadOnlyOptimal});
}

void DescriptorSetWriter::SetSampledImage(uint32_t binding, const Texture* texture)
{
    AddImageWrite(binding, vk::DescriptorType::eSampledImage,
                  {nullptr, texture->GetView(), vk::ImageLayout::eShaderReadOnlyOptimal});
}

void DescriptorSetWriter::SetSampler(uint32_t binding, vk::Sampler sampler)
{
    AddImageWrite(binding, vk::DescriptorType::eSampler, {sampler});
}

void DescriptorSetWriter::AddImageWrite(uint32_t binding, vk::DescriptorType type, const vk::DescriptorImageInfo& info)
{
    m_ImageInfos.push_back(info);
    vk::WriteDescriptorSet write;
    write.setDescriptorCount(1)
        .setDescriptorType(type)
        .setDstSet(VK_NULL_HANDLE)
        .setDstBinding(binding)
        .setImageInfo(m_ImageInfos.back());
    m_Writes.push_back(write);
}

void DescriptorSetWriter::SetUniformBuffer(uint32_t binding, const Buffer* buffer)
{
    vk::DescriptorBufferInfo bufferInfo;
    bufferInfo.setBuffer(buffer->GetBuffer())
        .setOffset(0)
        .setRange(buffer->GetSize());
    m_BufferInfos.push_back(bufferInfo);
    vk::WriteDescriptorSet write;
    write.setDescriptorCount(1)
        .setDescriptorType(vk::DescriptorType::eUniformBuffer)
        .setDstSet(VK_NULL_HANDLE)
        .setDstBinding(binding)
        .setBufferInfo(m_BufferInfos.back());
    m_Writes.push_back(write);
}

void DescriptorSetWriter::Write(vk::DescriptorSet set)
{
    auto device = Context::Instance().GetDevice();
    
    for (vk::WriteDescriptorSet& write : m_Writes) {
        write.dstSet = set;
    }
    
    device.updateDescriptorSets(m_Writes, {});
}

void DescriptorSetWriter::Clear()
{
    m_ImageInfos.clear();
    m_BufferInfos.clear();
    m_Writes.clear();
}
