#include "Layouts.hlsli"

struct Camera
{
    float4x4 Projection;
    float4x4 View;
    float4x4 ViewProjection;
};

struct Constants
{
    float4x4 Model;
    float4x4 NormalMat;
};

// maximum of 128byte (2 mat4) for best compatibility 
[[vk::push_constant]]
Constants constants;

cbuffer camera : register(b0, space0)
{
    Camera camera;
}

cbuffer lightSpaceMatrix : register(b3, space0)
{
    float4x4 lightSpaceMatrix;
}

VSOutput_ColorTexWNomralWPosLPos main(VSInput_PosColorNormalTex input)
{
    VSOutput_ColorTexWNomralWPosLPos output = (VSOutput_ColorTexWNomralWPosLPos) 0;
    const float4 worldPosition = mul(constants.Model, float4(input.Position, 1.0));
    output.Position = mul(camera.ViewProjection, worldPosition);
    output.WorldPosition = worldPosition.xyz;
    output.Color = input.Color;
    output.Texcoord = input.Texcoord;
    output.WorldNormal = mul((float3x3)constants.NormalMat, input.Normal);
    output.LightPosition = mul(lightSpaceMatrix, worldPosition);

    return output;
}
