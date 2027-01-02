#include "Layouts.hlsli"

struct PointLight
{
    float3 Position;
    float3 Color;
};

struct Camera
{
    float3 Position;
};

cbuffer pointlights : register(b1, space0)
{
    PointLight pointlights[16];
    uint numLights;
}

cbuffer camera : register(b2, space0)
{
    Camera camera;
}

[[vk::combinedImageSampler]]
Texture2D<float4> baseColor : register(t0, space1);
[[vk::combinedImageSampler]]
SamplerState baseColorSampler : register(s0, space1);

Texture2D<float> shadowMap : register(t4, space0);
SamplerComparisonState shadowMapSampler : register(s5, space0);

float calcShadowPCF(float4 lightSpacePosition)
{
    if (lightSpacePosition.w <= 0.0)
        return 1.0;

    const float3 ndcPosition = lightSpacePosition.xyz / lightSpacePosition.w;
    if (any(abs(ndcPosition.xy) > 1.0) || ndcPosition.z < 0.0 || ndcPosition.z > 1.0)
        return 0.0;
    
    const float2 shadowUV = ndcPosition.xy * float2(0.5, -0.5) + 0.5;
    uint width, height;
    shadowMap.GetDimensions(width, height);
    const float2 texelSize = 1.0 / float2(width, height);
    float visibility = 0.0;
    for (int y = -1; y <= 1; y++)
    {
        for (int x = -1; x <= 1; x++)
        {
            float2 offset = float2(x, y) * texelSize;
            visibility += shadowMap.SampleCmpLevelZero(shadowMapSampler, shadowUV + offset, ndcPosition.z);
        }
    }
    visibility /= 9;
    
    return 1 - visibility;
}

float4 main(VSOutput_ColorTexWNomralWPosLPos input) : SV_TARGET
{
    const float specularStrength = 0.5f;

    const float3 N = normalize(input.WorldNormal);

    float3 diffuse = float3(0, 0, 0);
    float3 specular = float3(0, 0, 0);

    for (int i = 0; i < numLights; i++)
    {
        // Diffuse
        const float3 lightDir = normalize(pointlights[i].Position - input.WorldPosition);
        diffuse += pointlights[i].Color * max(dot(N, lightDir), 0.0);

        // Specular
        const float3 viewDir = normalize(camera.Position - input.WorldPosition);
        const float3 reflectDir = reflect(-lightDir, N);
        specular = specularStrength * pow(max(dot(viewDir, reflectDir), 0.0), 32) * pointlights[i].Color;
    }
    
    const float shadow = calcShadowPCF(input.LightPosition);
    const float4 albedo = baseColor.Sample(baseColorSampler, input.Texcoord);

    float3 finalColor = (1 - shadow) * (diffuse + specular) * albedo.rgb;

    return float4(finalColor, 1.0);
}
