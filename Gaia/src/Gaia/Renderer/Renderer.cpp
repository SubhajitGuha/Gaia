#include "pch.h"
#include "Renderer.h"
#include "Gaia/Scene/Scene.h"
#include "Vulkan/VulkanClasses.h"
#include "Shadows.h"
#include "ddgi.h"

#include "Gaia/Input.h"
#include "Gaia/Application.h"
#include "TaskScheduler.h"
#include "Texture.h"

namespace fs = std::filesystem;
namespace Gaia
{
    bool Renderer::isFirstFrame = true;
    VertexInput Renderer::vertexInput = VertexInput{};
        enki::TaskScheduler ts;
    void Renderer::onFirstFrame(Scene& scene)
    {
        //GBuffer render pipeline
        {
            ShaderModuleDesc smVertexDesc("E:/Gaia/Gaia/src/Gaia/Renderer/Shaders/g_buffer.vert.spv", Stage_Vert);
            ShaderModuleDesc smFragDesc("E:/Gaia/Gaia/src/Gaia/Renderer/Shaders/g_buffer.frag.spv", Stage_Frag);
            smVertexDesc.pushConstantSize = sizeof(pushConstants);
            smFragDesc.pushConstantSize = sizeof(pushConstants);

            vertexShaderModule = renderContext_->createShaderModule(smVertexDesc);
            fragmentShaderModule = renderContext_->createShaderModule(smFragDesc);

            RenderPipelineDesc rps{
                .topology = Topology_Triangle,
                .smVertex = vertexShaderModule,
                .smFragment = fragmentShaderModule,
                .depthFormat = Format_Z_F32,
                .cullMode = CullMode_Back,
                .windingMode = WindingMode_CCW,
                .polygonMode = PolygonMode_Fill,
            };
            
            //albedo
            rps.colorAttachments[0].format = Format_RGBA_UN8;
            rps.colorAttachments[0].blendEnabled = false;
            rps.colorAttachments[0].alphaBlendOp = BlendOp_Add;
            rps.colorAttachments[0].rgbBlendOp = BlendOp_Add;
            rps.colorAttachments[0].srcAlphaBlendFactor = BlendFactor_One;
            rps.colorAttachments[0].dstAlphaBlendFactor = BlendFactor_One;
            rps.colorAttachments[0].srcRGBBlendFactor = BlendFactor_SrcAlpha;
            rps.colorAttachments[0].dstRGBBlendFactor = BlendFactor_OneMinusSrcAlpha;

            //metallic roughness
            rps.colorAttachments[1].format = Format_RGBA_UN8;
            rps.colorAttachments[1].blendEnabled = false;

            //normal
            rps.colorAttachments[2].format = Format_RGBA_F16;
            rps.colorAttachments[2].blendEnabled = false;


            /*rps.descriptorSetLayout[0] = mvpMatrixDescriptorSetLayout;
            rps.descriptorSetLayout[1] = meshDescriptorSet;*/
            rps.descriptorSetLayout[0] = bindlessDescSetLayout;

            rps.vertexInput = vertexInput;

            renderPipelineGBuffer = renderContext_->createRenderPipeline(rps);
        }


        //gi render pipeline
        {
            /*ShaderModuleDesc smGIVertexDesc("E:/Gaia/Gaia/src/Gaia/Renderer/Shaders/global_illumination.vert.spv", Stage_Vert);
            ShaderModuleDesc smGIFragDesc("E:/Gaia/Gaia/src/Gaia/Renderer/Shaders/global_illumination.frag.spv", Stage_Frag);
            Holder<ShaderModuleHandle> giVertexShaderModule = renderContext_->createShaderModule(smGIVertexDesc);
            Holder<ShaderModuleHandle> giFragmentShaderModule = renderContext_->createShaderModule(smGIFragDesc);*/

            //RenderPipelineDesc giRps{
            // .topology = Topology_Triangle,
            // .smVertex = giVertexShaderModule,
            // .smFragment = giFragmentShaderModule,
            // .depthFormat = Format_Invalid,
            // .cullMode = CullMode_None,
            // .windingMode = WindingMode_CCW,
            // .polygonMode = PolygonMode_Fill,
            //};
            //giRps.colorAttachments[0].format = Format_RGBA_UN8;
            //giRps.colorAttachments[0].blendEnabled = false;

            ///*giRps.descriptorSetLayout[0] = mvpMatrixDescriptorSetLayout;
            //giRps.descriptorSetLayout[1] = gBufferDescSetLayout;*/
            //giRps.descriptorSetLayout[0] = bindlessDescSetLayout;
            //giRps.descriptorSetLayout[1] = gBufferDescSetLayout;

            //giRps.descriptorSetLayout[2] = ddgi_->getProbeDSL(); //get the DDGI probe irradiance and depth images DSL
            //giRps.descriptorSetLayout[3] = ddgi_->getDDGIParametersDSL();

            //renderPipelineGI = renderContext_->createRenderPipeline(giRps);
        }

        //deferred render pipeline
        {
            ShaderModuleDesc smVertexDesc("E:/Gaia/Gaia/src/Gaia/Renderer/Shaders/deferred.vert.spv", Stage_Vert);
            ShaderModuleDesc smFragDesc("E:/Gaia/Gaia/src/Gaia/Renderer/Shaders/deferred.frag.spv", Stage_Frag);
            smVertexDesc.pushConstantSize = sizeof(pushConstants);
            smFragDesc.pushConstantSize = sizeof(pushConstants);
            Holder<ShaderModuleHandle> giVertexShaderModule = renderContext_->createShaderModule(smVertexDesc);
            Holder<ShaderModuleHandle> giFragmentShaderModule = renderContext_->createShaderModule(smFragDesc);

            RenderPipelineDesc deffRpDesc{
            .topology = Topology_Triangle,
            .smVertex = giVertexShaderModule,
            .smFragment = giFragmentShaderModule,
            .depthFormat = Format_Invalid,
            .cullMode = CullMode_None,
            .windingMode = WindingMode_CCW,
            .polygonMode = PolygonMode_Fill,
            };
            deffRpDesc.colorAttachments[0].format = Format_RGBA_SRGB8;
            deffRpDesc.colorAttachments[0].blendEnabled = false;

            //deffRpDesc.descriptorSetLayout[0] = mvpMatrixDescriptorSetLayout;
            //deffRpDesc.descriptorSetLayout[2] = gBufferDescSetLayout; //get the DDGI probe irradiance and depth images DSL
            //deffRpDesc.descriptorSetLayout[3] = giOutputDescSetLayout;
            deffRpDesc.descriptorSetLayout[0] = bindlessDescSetLayout;
            deffRpDesc.descriptorSetLayout[1] = shadowDescSetLayout;
            deffRpDesc.descriptorSetLayout[2] = gBufferDescSetLayout;

            renderPipelineDeferred = renderContext_->createRenderPipeline(deffRpDesc);
        }
    }

    Renderer::Renderer(void* window, Scene& scene)
    {
        streamedVertexBuffer.reserve(16);
        streamedIndexBuffer.reserve(16);
        drawCounts.reserve(16);

        renderContext_ = std::make_unique<VulkanContext>(window);

        asyncSceneData = std::make_shared<AsyncSceneData>(renderContext_);

        //set up the vertex attributes
        vertexInput.attributes[0].binding = 0;
        vertexInput.attributes[0].format = Format_RGBA_F32;
        vertexInput.attributes[0].location = 0;
        vertexInput.attributes[0].offset = offsetof(LoadMesh::VertexAttributes, Position);

        vertexInput.attributes[1].binding = 0;
        vertexInput.attributes[1].format = Format_RG_F32;
        vertexInput.attributes[1].location = 1;
        vertexInput.attributes[1].offset = offsetof(LoadMesh::VertexAttributes, TextureCoordinate);

        vertexInput.attributes[2].binding = 0;
        vertexInput.attributes[2].format = Format_RGB_F32;
        vertexInput.attributes[2].location = 2;
        vertexInput.attributes[2].offset = offsetof(LoadMesh::VertexAttributes, Normal);

        vertexInput.attributes[3].binding = 0;
        vertexInput.attributes[3].format = Format_RGB_F32;
        vertexInput.attributes[3].location = 3;
        vertexInput.attributes[3].offset = offsetof(LoadMesh::VertexAttributes, Tangent);

        vertexInput.attributes[4].binding = 0;
        vertexInput.attributes[4].format = Format_R_UI32;
        vertexInput.attributes[4].location = 4;
        vertexInput.attributes[4].offset = offsetof(LoadMesh::VertexAttributes, materialId);

        vertexInput.attributes[5].binding = 0;
        vertexInput.attributes[5].format = Format_R_UI32;
        vertexInput.attributes[5].location = 5;
        vertexInput.attributes[5].offset = offsetof(LoadMesh::VertexAttributes, meshId);

        vertexInput.inputBindings[0].stride = sizeof(LoadMesh::VertexAttributes);


        auto windowSize = renderContext_->getWindowSize();

        TextureDesc gBuffRtDesc{
            .type = TextureType_2D,
            .format = Format_RGBA_UN8,
            .dimensions = {windowSize.first, windowSize.second, 1},
            .usage = TextureUsageBits_Attachment | TextureUsageBits_Sampled,
            .storage = StorageType_Device,
        };
        giTexture = renderContext_->createTexture(gBuffRtDesc);
        gBufferAlbedo = renderContext_->createTexture(gBuffRtDesc);
        gBufferMetallicRoughness = renderContext_->createTexture(gBuffRtDesc);
        gBuffRtDesc.format = Format_RGBA_F16;
        gBufferNormal = renderContext_->createTexture(gBuffRtDesc);

        TextureDesc rtDesc{
           .type = TextureType_2D,
           .format = Format_RGBA_SRGB8,
           .dimensions = {windowSize.first, windowSize.second, 1},
           .usage = TextureUsageBits_Attachment,
           .storage = StorageType_Device,
        };
        renderTarget_ = renderContext_->createTexture(rtDesc);

        rayTraceOutput = { static_cast<uint32_t>(windowSize.first * rayTraceOutputScale) , static_cast<uint32_t>(windowSize.second * rayTraceOutputScale)};
        
        TextureDesc rayTracingTexDesc{
            .type = TextureType_2D,
            .format = Format_RGBA_F32,
            .dimensions = {rayTraceOutput.first, rayTraceOutput.second, 1},
            .usage = TextureUsageBits_Storage | TextureUsageBits_Sampled,
            .storage = StorageType_Device,
        };
        rtOutputTexture = renderContext_->createTexture(rayTracingTexDesc);

        //change the image layout to general
        {
            ICommandBuffer& cmdBuf = renderContext_->acquireCommandBuffer();
            cmdBuf.cmdTransitionImageLayout(rtOutputTexture, ImageLayout_GENERAL);
            renderContext_->submit(cmdBuf);
        }

        createGpuMeshTexturesAndBuffers(scene);
        
        //create vertex, index buffers and build the acceleration structure
        //createStaticBuffers(scene);

        SamplerStateDesc samplerDesc{
            .minFilter = SamplerFilter_Linear,
            .magFilter = SamplerFilter_Linear,
            .mipMap = SamplerMip_Linear,
            .maxAnisotropic = 16,
        };

        imageSampler = renderContext_->createSampler(samplerDesc);

        SamplerStateDesc shadowSampler{
            .wrapU = SamplerWrap_ClampBorder,
            .wrapV = SamplerWrap_ClampBorder,
            .wrapW = SamplerWrap_ClampBorder,
            .depthCompareOp = CompareOp_LessEqual,
            .depthCompareEnabled = false ,
        };
        shadowImageSampler = renderContext_->createSampler(shadowSampler);

        TextureDesc depthTexDesc{
            .type = TextureType_2D,
            .format = Format_Z_F32,
            .dimensions = {windowSize.first, windowSize.second, 1},
            .usage = TextureUsageBits_Attachment | TextureUsageBits_Sampled,
            .storage = StorageType_Device,
        };

        depthAttachment = renderContext_->createTexture(depthTexDesc);
        BufferDesc bufDesc = {
            .usage_type = BufferUsageBits_Uniform,
            .storage_type = StorageType_Device,
            .size = sizeof(MVPMatrices),
        };
        mvpBuffer = renderContext_->createBuffer(bufDesc);

        BufferDesc bufDesc2 = {
           .usage_type = BufferUsageBits_Uniform,
           .storage_type = StorageType_HostVisible,
           .size = sizeof(MVPMatrices),
        };
        mvpBufferStaging = renderContext_->createBuffer(bufDesc2);

        BufferDesc lightParamBufferDesc{
            .usage_type = BufferUsageBits_Uniform,
           .storage_type = StorageType_Device,
           .size = sizeof(LightParameters),
        };
        lightParameterBuffer = renderContext_->createBuffer(lightParamBufferDesc);

        lightParamBufferDesc.storage_type = StorageType_HostVisible;
        lightParameterBufferStaging = renderContext_->createBuffer(lightParamBufferDesc);

        BufferDesc lightMatrixBufferDesc{
           .usage_type = BufferUsageBits_Uniform,
          .storage_type = StorageType_Device,
          .size = sizeof(LightData) * MAX_SHADOW_CASCADES,
        };
        lightMatricesBuffer = renderContext_->createBuffer(lightMatrixBufferDesc);

        lightMatrixBufferDesc.storage_type = StorageType_HostVisible;
        lightMatricesBufferStaging = renderContext_->createBuffer(lightMatrixBufferDesc);
        

        //create descriptor sets
        /*std::vector<DescriptorSetLayoutDesc> layoutDesc{
            DescriptorSetLayoutDesc{
                .binding = 0,
                .descriptorCount = 1,
                .descriptorType = DescriptorType_UniformBuffer,
                .shaderStage = Stage_Vert | Stage_Frag | Stage_RayGen | Stage_ClosestHit | Stage_Miss,
                .buffer = DescriptorSetLayoutDesc::getResource<BufferHandle>(mvpBuffer),
            },
             DescriptorSetLayoutDesc{
                .binding = 1,
                .descriptorCount = 1,
                .descriptorType = DescriptorType_StorageBuffer,
                .shaderStage = Stage_Vert | Stage_Frag | Stage_RayGen | Stage_ClosestHit | Stage_Miss,
                .buffer = DescriptorSetLayoutDesc::getResource<BufferHandle>(transformsBuffer),
            },
            DescriptorSetLayoutDesc{
                .binding = 2,
                .descriptorCount = 1,
                .descriptorType = DescriptorType_UniformBuffer,
                .shaderStage = Stage_Frag | Stage_Vert | Stage_RayGen | Stage_ClosestHit | Stage_Miss,
                .buffer = DescriptorSetLayoutDesc::getResource<BufferHandle>(lightParameterBuffer),
            },
           
        };*/
         //mvpMatrixDescriptorSetLayout = renderContext_->createDescriptorSetLayout(layoutDesc);
        bindlessDescSetLayout = renderContext_->createBindlessDescriptorSetLayout();
        renderContext_->updateDescriptorBuffer(bindlessDescSetLayout, mvpBuffer);
        //renderContext_->updateDescriptorBuffer(bindlessDescSetLayout, transformsBuffer);
        renderContext_->updateDescriptorBuffer(bindlessDescSetLayout, lightParameterBuffer);

         /*std::vector<DescriptorSetLayoutDesc> meshLayoutDesc{
             DescriptorSetLayoutDesc{
                 .binding = 0,
                 .descriptorCount = 1,
                 .descriptorType = DescriptorType_StorageBuffer,
                 .shaderStage = Stage_Frag | Stage_RayGen | Stage_ClosestHit | Stage_Miss,
                 .buffer = DescriptorSetLayoutDesc::getResource<BufferHandle>(materialsBuffer),
             },
             DescriptorSetLayoutDesc{
                 .binding = 1,
                 .descriptorCount = static_cast<uint32_t>(glTfTextures.size()),
                 .descriptorType = DescriptorType_CombinedImageSampler,
                 .shaderStage = Stage_Frag | Stage_RayGen | Stage_ClosestHit | Stage_Miss,
                 .texture = DescriptorSetLayoutDesc::getResource<TextureHandle>(glTfTextures),
                 .sampler = imageSampler,
             },
         };*/
        //meshDescriptorSet = renderContext_->createDescriptorSetLayout(meshLayoutDesc);
        
        //creating a default material
        MaterialGPU defaultMat;
        BufferDesc matBufferDesc{
            .usage_type = BufferUsageBits_Storage,
            .storage_type = StorageType_Device,
            .size = sizeof(Material),
        };
        materialsBuffer = renderContext_->createBuffer(matBufferDesc);
        matBufferDesc.storage_type = StorageType_HostVisible;
        auto stagingMaterialsBuffer = renderContext_->createBuffer(matBufferDesc);

        {
            ICommandBuffer& cmdBuff = renderContext_->acquireCommandBuffer();
            cmdBuff.copyBuffer(stagingMaterialsBuffer, &defaultMat, sizeof(Material));
            cmdBuff.cmdCopyBufferToBuffer(stagingMaterialsBuffer, materialsBuffer);
            renderContext_->submit(cmdBuff);
        }

        glm::mat4 defaultTransform = glm::mat4(1.0);
        BufferDesc transformBufferDesc{
            .usage_type = BufferUsageBits_Storage,
            .storage_type = StorageType_Device,
            .size = sizeof(glm::mat4),
        };
        transformsBuffer = renderContext_->createBuffer(transformBufferDesc);
        transformBufferDesc.storage_type = StorageType_HostVisible;
        auto stagingTransformBuffer = renderContext_->createBuffer(transformBufferDesc);

        {
            ICommandBuffer& cmdBuff = renderContext_->acquireCommandBuffer();
            cmdBuff.copyBuffer(stagingTransformBuffer, &defaultTransform, sizeof(glm::mat4));
            cmdBuff.cmdCopyBufferToBuffer(stagingTransformBuffer, transformsBuffer);
            renderContext_->submit(cmdBuff);
        }
        renderContext_->updateDescriptorBuffer(bindlessDescSetLayout, materialsBuffer);
        renderContext_->updateDescriptorBuffer(bindlessDescSetLayout, transformsBuffer);

        /*for(TextureHandle texHandle : glTfTextures)
            renderContext_->updateDescriptorTexture(bindlessDescSetLayout, texHandle, imageSampler);*/

        BufferHandle matBufferHandle = materialsBuffer;
        BufferHandle transformBufferHandle = transformsBuffer;
        pushConstants[0] = matBufferHandle.index();
        pushConstants[1] = transformBufferHandle.index();
        pushConstants[2] = static_cast<BufferHandle>(mvpBuffer).index();
        pushConstants[3] = static_cast<BufferHandle>(lightParameterBuffer ).index();

       /* std::vector<DescriptorSetLayoutDesc> rayTraceImageDSLDesc{
            DescriptorSetLayoutDesc{
                .binding = 0,
                .descriptorCount = 1,
                .descriptorType = DescriptorType_CombinedImageSampler,
                .shaderStage = Stage_Frag | Stage_RayGen | Stage_ClosestHit | Stage_Miss,
                .texture = DescriptorSetLayoutDesc::getResource<TextureHandle>(rtOutputTexture),
                .sampler = imageSampler,
            },
        };
        rayTraceImageDescSetLayout = renderContext_->createDescriptorSetLayout(rayTraceImageDSLDesc);*/

        //create the components
        ShadowDescriptor shadowDesc{
            .numCascades = 4,
            .maxShadowMapRes = 4096,
            .minShadowMapRes = 128,
        };
        shadows_ = Shadows::create(shadowDesc, this, scene);

        std::vector<DescriptorSetLayoutDesc> shadowDslDesc{
              DescriptorSetLayoutDesc{
               .binding = 0,
               .descriptorCount = 1,
               .descriptorType = DescriptorType_UniformBuffer,
               .shaderStage = Stage_Frag | Stage_Vert,
               .buffer = DescriptorSetLayoutDesc::getResource<BufferHandle>(lightMatricesBuffer),
              },
              DescriptorSetLayoutDesc{
                 .binding = 1,
                 .descriptorCount = (uint32_t)shadows_->shadowCascadeTextures_.size(),
                 .descriptorType = DescriptorType_CombinedImageSampler,
                 .shaderStage = Stage_Frag,
                 .texture = DescriptorSetLayoutDesc::getResource<TextureHandle>(shadows_->shadowCascadeTextures_),
                 .sampler = shadowImageSampler,
             }
        };
        shadowDescSetLayout = renderContext_->createDescriptorSetLayout(shadowDslDesc);
 
        /*std::vector<DescriptorSetLayoutDesc> accelStructDSLDesc{
             DescriptorSetLayoutDesc{
              .binding = 0,
              .descriptorCount = 1,
              .descriptorType = DescriptorType_AccelerationStructure,
              .shaderStage = Stage_Frag | Stage_Vert | Stage_RayGen | Stage_ClosestHit,
              .accelStructure = TLAS
            },
        };
        accelStructureDescSetLayout = renderContext_->createDescriptorSetLayout(accelStructDSLDesc);*/
        
        /*std::vector<DescriptorSetLayoutDesc> geometryBufferAddressDSLDesc{
            DescriptorSetLayoutDesc{
             .binding = 0,
             .descriptorCount = 1,
             .descriptorType = DescriptorType_StorageBuffer,
             .shaderStage = Stage_Frag | Stage_Vert | Stage_RayGen | Stage_ClosestHit,
             .buffer = DescriptorSetLayoutDesc::getResource<BufferHandle>(geometryBufferAddress),
           },
           DescriptorSetLayoutDesc{
             .binding = 1,
             .descriptorCount = 1,
             .descriptorType = DescriptorType_StorageImage,
             .shaderStage = Stage_Frag | Stage_Vert | Stage_RayGen | Stage_ClosestHit,
             .texture = DescriptorSetLayoutDesc::getResource<TextureHandle>(rtOutputTexture),
           },
        };

        geometryBufferAddressDescSetLayout = renderContext_->createDescriptorSetLayout(geometryBufferAddressDSLDesc);*/

        //GBuffer descriptor sets
        //transition to a correct layout
        {
            ICommandBuffer& cmdBuf = renderContext_->acquireCommandBuffer();
            cmdBuf.cmdTransitionImageLayout(depthAttachment, ImageLayout_SHADER_READ_ONLY_OPTIMAL);
            cmdBuf.cmdTransitionImageLayout(gBufferAlbedo, ImageLayout_SHADER_READ_ONLY_OPTIMAL);
            cmdBuf.cmdTransitionImageLayout(gBufferMetallicRoughness, ImageLayout_SHADER_READ_ONLY_OPTIMAL);
            cmdBuf.cmdTransitionImageLayout(gBufferNormal, ImageLayout_SHADER_READ_ONLY_OPTIMAL);
            cmdBuf.cmdTransitionImageLayout(giTexture, ImageLayout_SHADER_READ_ONLY_OPTIMAL);
            renderContext_->submit(cmdBuf);
        }
        std::vector<DescriptorSetLayoutDesc> gBufferDSLDesc{
           DescriptorSetLayoutDesc{
            .binding = 0,
            .descriptorCount = 1,
            .descriptorType = DescriptorType_CombinedImageSampler,
            .shaderStage = Stage_Frag | Stage_Vert,
            .texture = DescriptorSetLayoutDesc::getResource<TextureHandle>(depthAttachment),
            .sampler = imageSampler,
          },
           DescriptorSetLayoutDesc{
            .binding = 1,
            .descriptorCount = 1,
            .descriptorType = DescriptorType_CombinedImageSampler,
            .shaderStage = Stage_Frag | Stage_Vert,
            .texture = DescriptorSetLayoutDesc::getResource<TextureHandle>(gBufferAlbedo),
            .sampler = imageSampler,
          },
          DescriptorSetLayoutDesc{
            .binding = 2,
            .descriptorCount = 1,
            .descriptorType = DescriptorType_CombinedImageSampler,
            .shaderStage = Stage_Frag | Stage_Vert,
            .texture = DescriptorSetLayoutDesc::getResource<TextureHandle>(gBufferMetallicRoughness),
            .sampler = imageSampler,
          },
          DescriptorSetLayoutDesc{
            .binding = 3,
            .descriptorCount = 1,
            .descriptorType = DescriptorType_CombinedImageSampler,
            .shaderStage = Stage_Frag | Stage_Vert,
            .texture = DescriptorSetLayoutDesc::getResource<TextureHandle>(gBufferNormal),
            .sampler = imageSampler,
          },
        };

        gBufferDescSetLayout = renderContext_->createDescriptorSetLayout(gBufferDSLDesc);

        /*std::vector<DescriptorSetLayoutDesc> giDSLDesc
        {
             DescriptorSetLayoutDesc{
            .binding = 0,
            .descriptorCount = 1,
            .descriptorType = DescriptorType_CombinedImageSampler,
            .shaderStage = Stage_Frag | Stage_Vert,
            .texture = DescriptorSetLayoutDesc::getResource<TextureHandle>(giTexture),
            .sampler = imageSampler,
          },
        };
        giOutputDescSetLayout = renderContext_->createDescriptorSetLayout(giDSLDesc);*/

        /*ShaderModuleDesc rayGenShaderDesc("E:/Gaia/Gaia/src/Gaia/Renderer/Shaders/rayGen.rgen.spv", Stage_RayGen);
        ShaderModuleDesc missShaderDesc("E:/Gaia/Gaia/src/Gaia/Renderer/Shaders/rayMiss.rmiss.spv", Stage_Miss);
        ShaderModuleDesc shadowMissShaderDesc("E:/Gaia/Gaia/src/Gaia/Renderer/Shaders/shadowMiss.rmiss.spv", Stage_Miss);
        ShaderModuleDesc closestHitShaderDesc("E:/Gaia/Gaia/src/Gaia/Renderer/Shaders/closestHit.rchit.spv", Stage_ClosestHit);

        rayGenShaderModule = renderContext_->createShaderModule(rayGenShaderDesc);
        missShaderModule = renderContext_->createShaderModule(missShaderDesc);
        shadowMissShaderModule = renderContext_->createShaderModule(shadowMissShaderDesc);
        closestHitShaderModule = renderContext_->createShaderModule(closestHitShaderDesc);

        RayTracingPipelineDesc rtpd{
            .smRayGen = rayGenShaderModule,
            .smClosestHit = closestHitShaderModule,
        };
        rtpd.smMiss[0] = missShaderModule;
        rtpd.smMiss[1] = shadowMissShaderModule;

        rtpd.descriptorSetLayout[0] = accelStructureDescSetLayout;
        rtpd.descriptorSetLayout[1] = geometryBufferAddressDescSetLayout;
        rtpd.descriptorSetLayout[2] = mvpMatrixDescriptorSetLayout;
        rtpd.descriptorSetLayout[3] = meshDescriptorSet;

        rtPipeline = renderContext_->createRayTracingPipeline(rtpd);

        ddgi_ = DDGI::create(this, scene);*/
    }
    Renderer::~Renderer()
    {
        renderContext_.release();
    }
    void Renderer::createGpuMeshTexturesAndBuffers(Scene& scene)
    {
        ////lamda function that constructs a texture handle and copies the gltf texture data to there
        //auto textureFunction = [&](Texture& gltfTexture, Format _textureFormat)->TextureHandle {
        //    Texture& texture = gltfTexture;
        //    TextureDesc Desc{
        //        .type = TextureType_2D,
        //        .format = _textureFormat,
        //        .dimensions = {(uint32_t)texture.width, (uint32_t)texture.height, 1},
        //        .usage = TextureUsageBits_Sampled,
        //        .numMipLevels = 1,
        //        .storage = StorageType_Device,
        //        .generateMipmaps = false,
        //    };
        //    glTfTextures.push_back(renderContext_->createTexture(Desc));
        //    Holder<TextureHandle>& _textureHandle = glTfTextures.back();

        //    BufferDesc stagingBufferDesc{
        //        .usage_type = BufferUsageBits_Storage,
        //        .storage_type = StorageType_HostVisible,
        //        .size = texture.textureData.size(),
        //    };
        //    Holder<BufferHandle> stagingBufferHandle = renderContext_->createBuffer(stagingBufferDesc);

        //    //copy the texture data to the gpu texture
        //    {
        //        ICommandBuffer& cmdBuffer = renderContext_->acquireCommandBuffer();
        //        cmdBuffer.copyBuffer(stagingBufferHandle, texture.textureData.data(), texture.textureData.size());
        //        cmdBuffer.cmdTransitionImageLayout(_textureHandle, ImageLayout_TRANSFER_DST_OPTIMAL);
        //        cmdBuffer.cmdCopyBufferToImage(stagingBufferHandle, _textureHandle);
        //        cmdBuffer.cmdTransitionImageLayout(_textureHandle, ImageLayout_READ_ONLY_OPTIMAL);
        //        renderContext_->submit(cmdBuffer);
        //    }
        //    return _textureHandle;
        //    };

        //int numGpuTextures = 0;
        //std::vector<Material>& pbrMaterials = scene.getMaterials();
        //std::vector<Texture>& gltfTextures = scene.getTextures();
        //std::vector<glm::mat4>& globalTransforms = scene.getGlobalTransforms();

        //for (int i = 0; i < pbrMaterials.size(); i++)
        //{
        //    Material& pbrMaterial = pbrMaterials[i];

        //    //albedo texture
        //    if (pbrMaterial.baseColorTexture != -1)
        //    {
        //        TextureHandle texHandle = textureFunction(
        //            gltfTextures[pbrMaterial.baseColorTexture],
        //            Format_RGBA_SRGB8);
        //        pbrMaterial.baseColorTexture = texHandle.index();
        //        numGpuTextures++;
        //    }
        //    //normal Texture
        //    if (pbrMaterial.normalTexture != -1)
        //    {
        //        TextureHandle texHandle = textureFunction(
        //            gltfTextures[pbrMaterial.normalTexture],
        //            Format_RGBA_UN8);
        //        pbrMaterial.normalTexture = texHandle.index();
        //        numGpuTextures++;
        //    }
        //    //metallic roughness texture
        //    if (pbrMaterial.metallicRoughnessTexture != -1)
        //    {
        //        TextureHandle texHandle = textureFunction(
        //            gltfTextures[pbrMaterial.metallicRoughnessTexture],
        //            Format_RGBA_UN8);
        //        pbrMaterial.metallicRoughnessTexture = texHandle.index();
        //        numGpuTextures++;
        //    }
        //}
        //BufferDesc matBufferDesc{
        //    .usage_type = BufferUsageBits_Storage,
        //    .storage_type = StorageType_Device,
        //    .size = pbrMaterials.size() * sizeof(Material),
        //};
        //materialsBuffer = renderContext_->createBuffer(matBufferDesc);

        //matBufferDesc.storage_type = StorageType_HostVisible;
        //Holder<BufferHandle> materialsBufferStaging = renderContext_->createBuffer(matBufferDesc);

        //BufferDesc transformBufferDesc{
        //    .usage_type = BufferUsageBits_Storage,
        //    .storage_type = StorageType_Device,
        //    .size = globalTransforms.size() * sizeof(glm::mat4),
        //};
        //transformsBuffer = renderContext_->createBuffer(transformBufferDesc);

        //transformBufferDesc.storage_type = StorageType_HostVisible;
        //Holder<BufferHandle> transformBufferStaging = renderContext_->createBuffer(transformBufferDesc);

        ////copy the staging buffers to device visible buffers
        //{
        //    ICommandBuffer& cmdBuffer = renderContext_->acquireCommandBuffer();
        //    cmdBuffer.copyBuffer(materialsBufferStaging, pbrMaterials.data(), matBufferDesc.size);
        //    cmdBuffer.copyBuffer(transformBufferStaging, globalTransforms.data(), transformBufferDesc.size);
        //    cmdBuffer.cmdCopyBufferToBuffer(materialsBufferStaging, materialsBuffer);
        //    cmdBuffer.cmdCopyBufferToBuffer(transformBufferStaging, transformsBuffer);
        //    renderContext_->submit(cmdBuffer);
        //}
    }
    std::shared_ptr<Renderer> Renderer::create(void* window, Scene& scene)
    {
        GAIA_ASSERT(window, "Pass a valid window pointer");

        return std::make_shared<Renderer>(window, scene);
    }

    void Renderer::createStaticBuffers(Scene& scene) 
    {
        //std::vector<LoadMesh::VertexAttributes> buffer;
        //std::vector<uint32_t> indicesBuffer;
        //std::vector<uint32_t> indicesBufferRT;

        //int totalIndices = 0;
        //for (auto& subMesh_ : scene.getMeshes())
        //{
        //    SubMesh& subMesh = subMesh_.second;
        //    for (int i = 0; i < subMesh.Vertices.size(); i++)
        //    {
        //        glm::vec3 transformed_normals = (subMesh.Normal[i]);//re-orienting the normals (do not include translation as normals only needs to be orinted)
        //        glm::vec3 transformed_tangents = (subMesh.Tangent[i]);
        //        glm::vec3 transformed_binormals = (subMesh.BiTangent[i]);
        //        buffer.push_back(LoadMesh::VertexAttributes(glm::vec4(subMesh.Vertices[i], 1.0), subMesh.TexCoord[i], transformed_normals, transformed_tangents,subMesh.m_MaterialID[i], subMesh.meshIndices[i]));
        //    }
        //    for (int i = 0; i < subMesh.indices.size(); i++)
        //    {  
        //        indicesBuffer.push_back(subMesh.indices[i] + totalIndices); //offset the indices
        //        indicesBufferRT.push_back(subMesh.indices[i]); //for RT indices I dont offset the indices
        //    }
        //    totalIndices += subMesh.Vertices.size();
        //}
        //BufferDesc vertexBufferDesc{
        //    .usage_type = BufferUsageBits_Vertex | BufferUsageBits_AccelStructBuildInputReadOnly,
        //    .storage_type = StorageType_Device,
        //    .size = buffer.size() * sizeof(LoadMesh::VertexAttributes),
        //};
        //vertexBuffer = renderContext_->createBuffer(vertexBufferDesc);

        //BufferDesc indexBufferDesc
        //{
        //    .usage_type = BufferUsageBits_Index | BufferUsageBits_AccelStructBuildInputReadOnly,
        //    .storage_type = StorageType_Device,
        //    .size = indicesBuffer.size() * sizeof(uint32_t),
        //};
        //indexBuffer = renderContext_->createBuffer(indexBufferDesc);
        //indexBufferRT = renderContext_->createBuffer(indexBufferDesc); //buffer sizes are same

        ////create temporary staging buffers
        //vertexBufferDesc.storage_type = StorageType_HostVisible;
        //Holder<BufferHandle> vertexBufferStaging = renderContext_->createBuffer(vertexBufferDesc);

        //indexBufferDesc.storage_type = StorageType_HostVisible;
        //Holder<BufferHandle> indexbufferStaging = renderContext_->createBuffer(indexBufferDesc);
        //Holder<BufferHandle> indexbufferStagingRT = renderContext_->createBuffer(indexBufferDesc);

        //numIndicesPerMesh = indicesBuffer.size();

        ////copy the staging buffers to device visible buffers
        //{
        //    ICommandBuffer& cmdBuffer = renderContext_->acquireCommandBuffer();
        //    cmdBuffer.copyBuffer(vertexBufferStaging, buffer.data(), vertexBufferDesc.size);
        //    cmdBuffer.copyBuffer(indexbufferStaging, indicesBuffer.data(), indexBufferDesc.size);
        //    cmdBuffer.copyBuffer(indexbufferStagingRT, indicesBufferRT.data(), indexBufferDesc.size);

        //    cmdBuffer.cmdCopyBufferToBuffer(vertexBufferStaging, vertexBuffer);
        //    cmdBuffer.cmdCopyBufferToBuffer(indexbufferStaging, indexBuffer);
        //    cmdBuffer.cmdCopyBufferToBuffer(indexbufferStagingRT, indexBufferRT);
        //    renderContext_->submit(cmdBuffer);
        //}

        ////need a 3x4 transform buffer for blas build
        //BufferDesc blasTransform{
        //    .usage_type = BufferUsageBits_AccelStructBuildInputReadOnly,
        //    .storage_type = StorageType_HostVisible,
        //    .size = sizeof(glm::mat3x4),
        //};
        //Holder<BufferHandle> transformBufferBLAS = renderContext_->createBuffer(blasTransform);
        //glm::mat3x4 tdata(1.0);
        //{
        //    auto& cmdBuffer = renderContext_->acquireCommandBuffer();
        //    cmdBuffer.copyBuffer(transformBufferBLAS, &tdata[0][0], sizeof(glm::mat3x4));
        //    renderContext_->submit(cmdBuffer);
        //}

        ////create blas for every sub meshes and also record the gpu addresses
        //std::vector<MeshGPUBufferAddress> gpuAddresses;
        //uint32_t offset = 0;
        //uint32_t index_offset = 0;
        //for (auto& subMesh_ : scene.getMeshes())
        //{
        //    SubMesh& subMesh = subMesh_.second;
        //    AccelStructDesc blasDesc{
        //        .type = AccelStructType_BLAS,
        //        .geometryType = AccelStructGeomType_Triangles,
        //        .geometryFlags = AccelStructGeometryFlagBits_Opaque,
        //        .vertexFormat = Format_RGB_F32,
        //        .vertexBufferAddress = renderContext_->gpuAddress(vertexBuffer, sizeof(LoadMesh::VertexAttributes) * offset),
        //        .vertexStride = sizeof(LoadMesh::VertexAttributes),
        //        .numVertices = static_cast<uint32_t>(subMesh.Vertices.size()),
        //        .indexFormat = IndexFormat_U32,
        //        .indexBufferAddress = renderContext_->gpuAddress(indexBufferRT, sizeof(uint32_t) * index_offset),
        //        .transformBufferAddress = renderContext_->gpuAddress(transformBufferBLAS),
        //        .buildrange = {.primitiveCount = static_cast<uint32_t>(subMesh.indices.size()/3) },
        //        .buildFlags = AccelStructBuildFlagBits_PreferFastTrace
        //    };
        //    gpuAddresses.push_back({.vertexBufferAddress = blasDesc.vertexBufferAddress, .indexBufferAddress=blasDesc.indexBufferAddress});
        //    BLAS.push_back(renderContext_->createAccelerationStructure(blasDesc));
        //    offset += subMesh.Vertices.size();
        //    index_offset += subMesh.indices.size();
        //}

        ////copy the gpuAddresses buffer
        //BufferDesc gpuAddBufferDesc{
        //    .usage_type = BufferUsageBits_Storage,
        //    .storage_type = StorageType_Device,
        //    .size = gpuAddresses.size() * sizeof(MeshGPUBufferAddress),
        //};
        //geometryBufferAddress = renderContext_->createBuffer(gpuAddBufferDesc);

        //gpuAddBufferDesc.storage_type = StorageType_HostVisible;
        //Holder<BufferHandle> geometryBufferAddStaging = renderContext_->createBuffer(gpuAddBufferDesc);

        //{
        //    ICommandBuffer& cmdBuf = renderContext_->acquireCommandBuffer();
        //    cmdBuf.copyBuffer(geometryBufferAddStaging, gpuAddresses.data(), gpuAddBufferDesc.size);
        //    cmdBuf.cmdCopyBufferToBuffer(geometryBufferAddStaging, geometryBufferAddress);
        //    renderContext_->submit(cmdBuf);
        //}
        //
        //// Use transform matrices from the glTF nodes and convert to
        //std::vector<glm::mat3x4> transformMatrices;
        //for (auto& transform : scene.getGlobalTransforms()) {
        //    glm::mat3x4 transformMatrix{};
        //    auto m = glm::mat3x4(glm::transpose(transform));
        //    memcpy(&transformMatrix, (void*)&m, sizeof(glm::mat3x4));
        //    transformMatrices.push_back(transformMatrix);
        //}
        //std::vector<AccelStructInstance> instances;
        //int index = 0;
        //for (auto& subMesh_ : scene.getMeshes())
        //{
        //    SubMesh& subMesh = subMesh_.second;
        //    instances.push_back({
        //        .transform = transformMatrices[subMesh.meshIndices[0]],
        //        .flags = AccelStructInstanceFlagBits_TriangleFacingCullDisable,
        //        .accelerationStructureReference = renderContext_->gpuAddress(BLAS[index++]),
        //        });
        //}
        //
        //BufferDesc instBufferDesc{
        //    .usage_type = BufferUsageBits_AccelStructBuildInputReadOnly,
        //    .storage_type = StorageType_Device,
        //    .size = sizeof(AccelStructInstance) * instances.size(),
        //};
        //instancesBuffer = renderContext_->createBuffer(instBufferDesc);

        //instBufferDesc.storage_type = StorageType_HostVisible;
        //Holder<BufferHandle> instanceBufferStaging = renderContext_->createBuffer(instBufferDesc);

        ////copy the instances buffer
        //{
        //    auto& cmdBuffer = renderContext_->acquireCommandBuffer();
        //    cmdBuffer.copyBuffer(instanceBufferStaging, instances.data(), instBufferDesc.size);
        //    cmdBuffer.cmdCopyBufferToBuffer(instanceBufferStaging, instancesBuffer);
        //    renderContext_->submit(cmdBuffer);
        //}

        //AccelStructDesc tlasDesc{
        //     .type = AccelStructType_TLAS,
        //     .geometryType = AccelStructGeomType_Instances,
        //     .instancesBufferAddress = renderContext_->gpuAddress(instancesBuffer),
        //     .buildrange = {.primitiveCount = static_cast<uint32_t>(instances.size())},
        //     .buildFlags = AccelStructBuildFlagBits_PreferFastTrace | AccelStructBuildFlagBits_AllowUpdate,
        //};
        //TLAS = renderContext_->createAccelerationStructure(tlasDesc);
    }
    void Renderer::update(Scene& scene)
    {
        if (Input::IsButtonPressed(0) || Input::IsButtonPressed(1) || Input::IsButtonPressed(2))
            Application::frameNum = 0;
        if (scene.isTransformUpdated())
        {
            scene.updateSceneBounds();
            //ddgi_->updateBuffers(scene);

            //BufferDesc transformBufferDesc{
            //   .usage_type = BufferUsageBits_Storage,
            //   .storage_type = StorageType_HostVisible,
            //   .size = scene.getGlobalTransforms().size() * sizeof(glm::mat4),
            //};
            //Holder<BufferHandle> transformBufferStaging = renderContext_->createBuffer(transformBufferDesc);

            ////copy the staging buffers to device visible buffers
            //{
            //    ICommandBuffer& cmdBuffer = renderContext_->acquireCommandBuffer();
            //    cmdBuffer.copyBuffer(transformBufferStaging, scene.getGlobalTransforms().data(), transformBufferDesc.size);
            //    cmdBuffer.cmdCopyBufferToBuffer(transformBufferStaging, transformsBuffer);
            //    renderContext_->submit(cmdBuffer);
            //}

            ////update tlas
            //// Use transform matrices from the glTF nodes and convert to
            //std::vector<glm::mat3x4> transformMatrices;
            //for (auto& transform : scene.getGlobalTransforms()) {
            //    glm::mat3x4 transformMatrix{};
            //    auto m = glm::mat3x4(glm::transpose(transform));
            //    memcpy(&transformMatrix, (void*)&m, sizeof(glm::mat3x4));
            //    transformMatrices.push_back(transformMatrix);
            //}

            //std::vector<AccelStructInstance> instances;
            //int index = 0;
            //for (auto& subMesh_ : scene.getMeshes())
            //{
            //    SubMesh& subMesh = subMesh_.second;
            //    instances.push_back({
            //        .transform = transformMatrices[subMesh.meshIndices[0]],
            //        .flags = AccelStructInstanceFlagBits_TriangleFacingCullDisable,
            //        .accelerationStructureReference = renderContext_->gpuAddress(BLAS[index++]),
            //        });
            //}

            //BufferDesc instBufferDesc{
            //    .usage_type = BufferUsageBits_AccelStructBuildInputReadOnly,
            //    .storage_type = StorageType_HostVisible,
            //    .size = sizeof(AccelStructInstance) * instances.size(),
            //};
            //Holder<BufferHandle> instanceBufferStaging = renderContext_->createBuffer(instBufferDesc);

            ////copy the instances buffer
            //{
            //    auto& cmdBuffer = renderContext_->acquireCommandBuffer();
            //    cmdBuffer.copyBuffer(instanceBufferStaging, instances.data(), instBufferDesc.size);
            //    cmdBuffer.cmdCopyBufferToBuffer(instanceBufferStaging, instancesBuffer);
            //    renderContext_->submit(cmdBuffer);
            //}

            //ICommandBuffer& cmdBuf = renderContext_->acquireCommandBuffer();
            //cmdBuf.cmdUpdateTLAS(TLAS, instancesBuffer);
            //renderContext_->submit(cmdBuf);
        }
        if (streamedVertexBuffer.size() > 0)
            shadows_->update(scene);
        //ddgi_->update(scene);
        //LoadMesh& mesh = scene.getMesh();

        EditorCamera& camera = scene.getMainCamera();
        mvpData.view = camera.GetViewMatrix();
        mvpData.projection = camera.GetProjectionMatrix();
        mvpData.viewDir = camera.GetViewDirection();
        mvpData.camPos = camera.GetCameraPosition();
        mvpData.frameNumber = Application::frameNum;

        {
            ICommandBuffer& cmdBuffer = renderContext_->acquireCommandBuffer();
            cmdBuffer.copyBuffer(mvpBufferStaging, &mvpData, sizeof(MVPMatrices));
            cmdBuffer.copyBuffer(lightParameterBufferStaging, &scene.lightParameter.color, sizeof(LightParameters));
            if (streamedVertexBuffer.size() > 0)
            cmdBuffer.copyBuffer(lightMatricesBufferStaging, &shadows_->lightData_[0], sizeof(LightData) * MAX_SHADOW_CASCADES);

            cmdBuffer.cmdCopyBufferToBuffer(mvpBufferStaging, mvpBuffer);
            cmdBuffer.cmdCopyBufferToBuffer(lightParameterBufferStaging, lightParameterBuffer);
            if (streamedVertexBuffer.size() > 0)
            cmdBuffer.cmdCopyBufferToBuffer(lightMatricesBufferStaging, lightMatricesBuffer);
            renderContext_->submit(cmdBuffer);
        }

    }

    void Renderer::windowResize(uint32_t width, uint32_t height)
    {
    }

    void Renderer::render(Scene& scene)
    {
        if (isFirstFrame)
        {
            onFirstFrame(scene);
        }
        if (streamedVertexBuffer.size() > 0)
            shadows_->render(scene);
        //ddgi_->render(scene);
        auto windowSize = renderContext_->getWindowSize();
        ////hardware acc ray tracing
        //{
        //    ICommandBuffer& cmdBuffer = renderContext_->acquireCommandBuffer();
        //    cmdBuffer.cmdTransitionImageLayout(rtOutputTexture, ImageLayout_GENERAL);
        //    cmdBuffer.cmdBindRayTracingPipeline(rtPipeline);
        //    cmdBuffer.cmdBindRayTracingDescriptorSets(0, rtPipeline, { accelStructureDescSetLayout, geometryBufferAddressDescSetLayout, mvpMatrixDescriptorSetLayout, meshDescriptorSet });
        //    cmdBuffer.cmdTraceRays(rayTraceOutput.first, rayTraceOutput.second, 1, rtPipeline);
        //    renderContext_->submit(cmdBuffer);
        //}
        /*if(Application::frameNum == 0)
        {
            ICommandBuffer& cmdBuffer = renderContext_->acquireCommandBuffer();
            cmdBuffer.cmdTransitionImageLayout(rtOutputTexture, ImageLayout_TRANSFER_SRC_OPTIMAL);
            cmdBuffer.cmdTransitionImageLayout(renderTarget_, ImageLayout_TRANSFER_DST_OPTIMAL);
            cmdBuffer.cmdBlitImage(rtOutputTexture, renderTarget_);
            renderContext_->submit(cmdBuffer);
        }
        else 
        {
            ICommandBuffer& cmdBuffer = renderContext_->acquireCommandBuffer();
            cmdBuffer.cmdTransitionImageLayout(rtOutputTexture, ImageLayout_TRANSFER_SRC_OPTIMAL);
            cmdBuffer.cmdTransitionImageLayout(renderTarget_, ImageLayout_TRANSFER_DST_OPTIMAL);
            cmdBuffer.cmdBlitImage(rtOutputTexture, renderTarget_);
            renderContext_->submit(cmdBuffer);
        }*/

        ///TEST code
        {
            /*std::lock_guard<std::mutex> lock(asyncSceneData->ResourceLoaderMutex);
            if (asyncSceneData->resource.size() > 0)
            {
                auto t1 = std::chrono::high_resolution_clock::now();
                for (int i = 0; i < asyncSceneData->resource.size(); i++)
                {
                    AsyncSceneData::GpuResources& resource = asyncSceneData->resource[i];
                    streamedVertexBuffer.push_back(std::move(resource.vertexBuffer));
                    streamedIndexBuffer.push_back(std::move(resource.indexBuffer));
                    streamedNumIndices.push_back(std::move(resource.numIndices));
                }
                auto t2 = std::chrono::high_resolution_clock::now();
                auto diff = std::chrono::duration_cast<std::chrono::nanoseconds>(t2 - t1);
                GAIA_CORE_INFO("Time taken to copy resource handles from IO thread is {}", diff);
                asyncSceneData->resource.clear();
            }*/
            if (asyncSceneData->resources.get() != nullptr)
            {
                auto t1 = std::chrono::high_resolution_clock::now();
                auto& resource = asyncSceneData->resources;
                if(((BufferHandle)resource->vertexBuffer).isValid() && ((BufferHandle)resource->indexBuffer).isValid()
                    && ((BufferHandle)resource->indirectCommandsBuffer).isValid() && ((BufferHandle)resource->material).isValid()
                    && resource->numCommands!=-1)
                {
                    std::lock_guard<std::mutex> lock(asyncSceneData->ResourceLoaderMutex);

                    streamedVertexBuffer.push_back(std::move(resource->vertexBuffer));
                    streamedIndexBuffer.push_back(std::move(resource->indexBuffer));
                    streamedMaterialsBuffer.push_back(std::move(resource->material));
                    streamedTransformBuffer.push_back(std::move(resource->transform));
                    indirectDrawCmdsBuffer.push_back(std::move(resource->indirectCommandsBuffer));
                    drawCounts.push_back(resource->numCommands);
                    asyncSceneData->resources.reset();
                }

                renderContext_->updateDescriptorBuffer(bindlessDescSetLayout, streamedMaterialsBuffer.back());
                renderContext_->updateDescriptorBuffer(bindlessDescSetLayout, streamedTransformBuffer.back());
                //TODO needs change create a mechanism where textures will be updated after uploading to the gpu
                for (auto& texResource : Texture::GetGlobalTextureResource())
                {
                    renderContext_->updateDescriptorTexture(bindlessDescSetLayout, texResource.second->GetGpuHandle(), imageSampler);
                }
                auto t2 = std::chrono::high_resolution_clock::now();
                auto diff = std::chrono::duration_cast<std::chrono::nanoseconds>(t2 - t1);
                GAIA_CORE_INFO("Time taken to copy resource handles from IO thread is {}", diff);
            }
        }
        if(streamedVertexBuffer.size()>0)
        {
            ICommandBuffer& cmdBuffer = renderContext_->acquireCommandBuffer();
            cmdBuffer.cmdTransitionImageLayout(gBufferAlbedo, ImageLayout_COLOR_ATTACHMENT_OPTIMAL);
            cmdBuffer.cmdTransitionImageLayout(gBufferMetallicRoughness, ImageLayout_COLOR_ATTACHMENT_OPTIMAL);
            cmdBuffer.cmdTransitionImageLayout(gBufferNormal, ImageLayout_COLOR_ATTACHMENT_OPTIMAL);
            cmdBuffer.cmdTransitionImageLayout(depthAttachment, ImageLayout_DEPTH_ATTACHMENT_OPTIMAL);
            ClearValue clearVal = {
             .colorValue = {0.3,0.3,0.3,1.0},
             .depthClearValue = 1.0,
            };

            cmdBuffer.cmdBeginRendering({gBufferAlbedo, gBufferMetallicRoughness, gBufferNormal}, depthAttachment, &clearVal);
            cmdBuffer.cmdBindGraphicsPipeline(renderPipelineGBuffer);
            std::pair<uint32_t, uint32_t> windowDimensions = renderContext_->getWindowSize();
            cmdBuffer.cmdSetViewport(Viewport{
                .width = (float)windowDimensions.first,
                .height = (float)windowDimensions.second,
                .minDepth = 0.0,
                .maxDepth = 1.0 });
            cmdBuffer.cmdSetScissor(Scissor{
                .width = windowDimensions.first,
                .height = windowDimensions.second,
                });
            
            BufferHandle matBufferHandle = streamedMaterialsBuffer[0];
            pushConstants[0] = matBufferHandle.index();
            pushConstants[1] = ((BufferHandle)streamedTransformBuffer[0]).index();
            cmdBuffer.cmdPushConstants(renderPipelineGBuffer, Stage_Frag | Stage_Vert, pushConstants, sizeof(pushConstants), 0);
            cmdBuffer.cmdBindGraphicsDescriptorSets(0, renderPipelineGBuffer, {
                bindlessDescSetLayout
                /*mvpMatrixDescriptorSetLayout,
                meshDescriptorSet,*/
                });
            //draw the batched mesh
            {
                /*cmdBuffer.cmdBindVertexBuffer(0, vertexBuffer, 0);
                cmdBuffer.cmdBindIndexBuffer(indexBuffer, IndexFormat_U32, 0);

                cmdBuffer.cmdDrawIndexed(numIndicesPerMesh, 1, 0, 0, 0);*/
            }

            //TEST------REMOVE---------
            
            for (int i = 0; i < streamedVertexBuffer.size(); i++)
            {
                BufferHandle vertexBufferHandle = streamedVertexBuffer[i];
                BufferHandle indexBufferHandle = streamedIndexBuffer[i];
                //uint32_t totalIndices = streamedNumIndices[i];
                if (vertexBufferHandle.isValid() && indexBufferHandle.isValid())
                {
                    cmdBuffer.cmdBindVertexBuffer(0, vertexBufferHandle, 0);
                    cmdBuffer.cmdBindIndexBuffer(indexBufferHandle, IndexFormat_U32, 0);          
                    cmdBuffer.cmdDrawIndexedIndirect(indirectDrawCmdsBuffer[i],0,drawCounts[i],sizeof(IndexedIndirectCommand));
                }
            }
            
            cmdBuffer.cmdEndRendering();
            renderContext_->submit(cmdBuffer);
        }

        ////global illumination pass
        //{
        //    ICommandBuffer& cmdBuffer = renderContext_->acquireCommandBuffer();
        //    cmdBuffer.cmdTransitionImageLayout(giTexture, ImageLayout_COLOR_ATTACHMENT_OPTIMAL);
        //    cmdBuffer.cmdTransitionImageLayout(ddgi_->getProbeIrradianceImage(), ImageLayout_SHADER_READ_ONLY_OPTIMAL);
        //    cmdBuffer.cmdTransitionImageLayout(ddgi_->getProbeDepthImage(), ImageLayout_SHADER_READ_ONLY_OPTIMAL);
        //    cmdBuffer.cmdTransitionImageLayout(depthAttachment, ImageLayout_SHADER_READ_ONLY_OPTIMAL);
        //    cmdBuffer.cmdTransitionImageLayout(gBufferAlbedo, ImageLayout_SHADER_READ_ONLY_OPTIMAL);
        //    cmdBuffer.cmdTransitionImageLayout(gBufferMetallicRoughness, ImageLayout_SHADER_READ_ONLY_OPTIMAL);
        //    cmdBuffer.cmdTransitionImageLayout(gBufferNormal, ImageLayout_SHADER_READ_ONLY_OPTIMAL);

        //    ClearValue clearVal = {
        //     .colorValue = {1.0,1.0,0.3,1.0},
        //     .depthClearValue = 1.0,
        //    };
        //    cmdBuffer.cmdBeginRendering(giTexture, {}, &clearVal);
        //    cmdBuffer.cmdBindGraphicsPipeline(renderPipelineGI);
        //    std::pair<uint32_t, uint32_t> windowDimensions = renderContext_->getWindowSize();
        //    cmdBuffer.cmdSetViewport(Viewport{
        //        .width = (float)windowDimensions.first,
        //        .height = (float)windowDimensions.second,
        //        .minDepth = 0.0,
        //        .maxDepth = 1.0 });
        //    cmdBuffer.cmdSetScissor(Scissor{
        //        .width = windowDimensions.first,
        //        .height = windowDimensions.second,
        //        });
        //    cmdBuffer.cmdBindGraphicsDescriptorSets(0, renderPipelineGI, {
        //        mvpMatrixDescriptorSetLayout,
        //        gBufferDescSetLayout,
        //        ddgi_->getProbeDSL(),
        //        ddgi_->getDDGIParametersDSL(),
        //        });
        //    cmdBuffer.cmdDraw(3, 1, 0, 0);
        //    cmdBuffer.cmdEndRendering();
        //    renderContext_->submit(cmdBuffer);
        //}
        // 
        //deferred render pass
        if (streamedVertexBuffer.size()>0)
        {
            ICommandBuffer& cmdBuffer = renderContext_->acquireCommandBuffer();
            cmdBuffer.cmdTransitionImageLayout(renderTarget_, ImageLayout_COLOR_ATTACHMENT_OPTIMAL);
            cmdBuffer.cmdTransitionImageLayout(giTexture, ImageLayout_SHADER_READ_ONLY_OPTIMAL);
            cmdBuffer.cmdTransitionImageLayout(depthAttachment, ImageLayout_SHADER_READ_ONLY_OPTIMAL);
            cmdBuffer.cmdTransitionImageLayout(gBufferAlbedo, ImageLayout_SHADER_READ_ONLY_OPTIMAL);
            cmdBuffer.cmdTransitionImageLayout(gBufferMetallicRoughness, ImageLayout_SHADER_READ_ONLY_OPTIMAL);
            cmdBuffer.cmdTransitionImageLayout(gBufferNormal, ImageLayout_SHADER_READ_ONLY_OPTIMAL);

            ClearValue clearVal = {
             .colorValue = {0.5,0.6,1.0,1.0},
             .depthClearValue = 1.0,
            };
            cmdBuffer.cmdBeginRendering(renderTarget_, {}, &clearVal);
            cmdBuffer.cmdBindGraphicsPipeline(renderPipelineDeferred);
            std::pair<uint32_t, uint32_t> windowDimensions = renderContext_->getWindowSize();
            cmdBuffer.cmdSetViewport(Viewport{
                .width = (float)windowDimensions.first,
                .height = (float)windowDimensions.second,
                .minDepth = 0.0,
                .maxDepth = 1.0 });
            cmdBuffer.cmdSetScissor(Scissor{
                .width = windowDimensions.first,
                .height = windowDimensions.second,
                });
            cmdBuffer.cmdPushConstants(renderPipelineDeferred, Stage_Frag | Stage_Vert, pushConstants, sizeof(pushConstants), 0);

            cmdBuffer.cmdBindGraphicsDescriptorSets(0, renderPipelineDeferred, {
                bindlessDescSetLayout,
                //mvpMatrixDescriptorSetLayout,
                shadowDescSetLayout,
                gBufferDescSetLayout,
                //giOutputDescSetLayout,
                });
            cmdBuffer.cmdDraw(3, 1, 0, 0);
            cmdBuffer.cmdEndRendering();
            renderContext_->submit(cmdBuffer);
        }
        else {

            ICommandBuffer& cmdBuf = renderContext_->acquireCommandBuffer();
            cmdBuf.cmdTransitionImageLayout(renderTarget_, ImageLayout_COLOR_ATTACHMENT_OPTIMAL);
            ClearValue clearVal = {
             .colorValue = {0.5,0.6,1.0,1.0},
             .depthClearValue = 1.0,
            };
            cmdBuf.cmdBeginRendering(renderTarget_, {}, & clearVal);
            std::pair<uint32_t, uint32_t> windowDimensions = renderContext_->getWindowSize();
            cmdBuf.cmdSetViewport(Viewport{
                .width = (float)windowDimensions.first,
                .height = (float)windowDimensions.second,
                .minDepth = 0.0,
                .maxDepth = 1.0 });
            cmdBuf.cmdSetScissor(Scissor{
                .width = windowDimensions.first,
                .height = windowDimensions.second,
                });
            cmdBuf.cmdEndRendering();
            renderContext_->submit(cmdBuf);
        }

        if (Renderer::isFirstFrame)
            Renderer::isFirstFrame = false;
    }

    AsyncSceneData::AsyncSceneData(std::unique_ptr<IContext>& context)
    {
        this->context = context.get();
        VulkanContext* vkCtx = dynamic_cast<VulkanContext*>(this->context);
        immediateCmds = new VulkanImmediateCommands(vkCtx->getDevice(), vkCtx->deviceQueues_.transferQueueFamilyIndex);
    }

    AsyncSceneData::~AsyncSceneData()
    {
        delete immediateCmds;
    }

    void AsyncSceneData::update()
    {
        if (m_MeshPaths.empty())
            return;
        GAIA_CORE_INFO("Loading mesh in thread id {}", std::this_thread::get_id());
        char* path = m_MeshPaths.front();
        m_MeshPaths.pop();
        LoadMesh mesh(path);
        if (!mesh.Load(path))
        {
            return;
        }

        std::vector<LoadMesh::VertexAttributes> buffer;
        std::vector<uint32_t> indicesBuffer;
        std::vector<IndexedIndirectCommand> indirectCmd;
        uint32_t firstIndex = 0;
        int vertexOffset = 0;
        int numCommands = 0;

        for (auto& subMesh_ : mesh.m_subMeshes)
        {

            SubMesh& subMesh = subMesh_.second;
            //load the vulkan buffers
            /*buffer.reserve(subMesh.Vertices.size());
            indicesBuffer.reserve(subMesh.indices.size());
            buffer.clear();
            indicesBuffer.clear();*/
            for (int i = 0; i < subMesh.Vertices.size(); i++)
            {
                glm::vec3 transformed_normals = (subMesh.Normal[i]);//re-orienting the normals (do not include translation as normals only needs to be orinted)
                glm::vec3 transformed_tangents = (subMesh.Tangent[i]);
                glm::vec3 transformed_binormals = (subMesh.BiTangent[i]);
                auto va = LoadMesh::VertexAttributes(glm::vec4(subMesh.Vertices[i], 1.0), subMesh.TexCoord[i], transformed_normals, transformed_tangents, subMesh.m_MaterialID[i], subMesh.meshIndices[i]);
                buffer.push_back(std::move(va));
            }
            for (int i = 0; i < subMesh.indices.size(); i++)
            {
                indicesBuffer.push_back(subMesh.indices[i]);// +totalIndices); //offset the indices
            }
            indirectCmd.emplace_back(IndexedIndirectCommand{
                    .indexCount = (uint32_t)subMesh.indices.size(),
                    .instanceCount = 1,
                    .firstIndex = firstIndex,
                    .vertexOffset = vertexOffset
                });
            firstIndex = indicesBuffer.size();
            vertexOffset = buffer.size();
            numCommands++;
        }
        BufferDesc vertexBufferDesc{
            .usage_type = BufferUsageBits_Vertex | BufferUsageBits_AccelStructBuildInputReadOnly,
            .storage_type = StorageType_Device,
            .size = buffer.size() * sizeof(LoadMesh::VertexAttributes),
        };

        BufferDesc indexBufferDesc
        {
            .usage_type = BufferUsageBits_Index | BufferUsageBits_AccelStructBuildInputReadOnly,
            .storage_type = StorageType_Device,
            .size = indicesBuffer.size() * sizeof(uint32_t),
        };

        BufferDesc indirectBufferDesc{
           .usage_type = BufferUsageBits_Storage | BufferUsageBits_Indirect,
           .storage_type = StorageType_Device,
           .size = indirectCmd.size() * sizeof(IndexedIndirectCommand),
        };

        //Materials________________________________________

        auto uploadTextureToGPU = [&](ref<Texture> texture) {
            VulkanContext* vkCtx = dynamic_cast<VulkanContext*>(this->context);
            std::unique_ptr<VulkanCommandBuffer> vulkanCmdBuffer = VulkanCommandBuffer::CreateCommandBuffer(vkCtx, immediateCmds);

            //texture create and upload
            texture->UploadToGPU(*this->context, *vulkanCmdBuffer);

            immediateCmds->submit(*vulkanCmdBuffer->getCommandBufferWrapper());
            VkFence submitFence = vulkanCmdBuffer->getCommandBufferWrapper()->fence_;
            if (submitFence != VK_NULL_HANDLE)
                vkWaitForFences(vkCtx->getDevice(), 1, &submitFence, VK_TRUE, UINT64_MAX);
            };
        std::vector<MaterialGPU> materialsGPU;
        materialsGPU.reserve(mesh.pbrMaterials.size());
        //materials and load the textures
        for (Material mat : mesh.pbrMaterials)
        {
            MaterialGPU gpuMat;
            gpuMat.baseColorFactor = mat.baseColorFactor;
            gpuMat.metallicFactor = mat.metallicFactor;
            gpuMat.normalStrength = mat.normalStrength;
            gpuMat.roughnessFactor = mat.roughnessFactor;

            //load the textures from mesh paths
            auto& albedoTex = Texture::Create(mat.baseColorTexturePath.c_str());
            uploadTextureToGPU(albedoTex);
            gpuMat.baseColorTexture = albedoTex->GetGpuHandle().index();

            auto& metallicTex = (Texture::Create(mat.metallicTexturePath.c_str()));
            uploadTextureToGPU(metallicTex);
            gpuMat.metallicTexture = metallicTex->GetGpuHandle().index();

            auto& normalTex = (Texture::Create(mat.normalTexturePath.c_str()));
            uploadTextureToGPU(normalTex);
            gpuMat.normalTexture = normalTex->GetGpuHandle().index();

            auto& roughTex = (Texture::Create(mat.roughnessTexturePath.c_str()));
            uploadTextureToGPU(roughTex);
            gpuMat.roughnessTexture = roughTex->GetGpuHandle().index();

            materialsGPU.push_back(gpuMat);
        }

        BufferDesc matBufferDesc{
            .usage_type = BufferUsageBits_Storage,
            .storage_type = StorageType_Device,
            .size = materialsGPU.size() * sizeof(MaterialGPU),
        };

        //Transforms
        BufferDesc transformBufferDesc{
            .usage_type = BufferUsageBits_Storage,
            .storage_type = StorageType_Device,
            .size = mesh.m_transforms.size()*sizeof(Transform),
        };

        std::lock_guard<std::mutex> lock(ResourceLoaderMutex);
        {
            resources = std::make_unique<GpuResources>(context, vertexBufferDesc, indexBufferDesc, indirectBufferDesc, matBufferDesc, transformBufferDesc, numCommands);

            //create temporary staging buffers
            vertexBufferDesc.storage_type = StorageType_HostVisible;
            Holder<BufferHandle> vertexBufferStaging = context->createBuffer(vertexBufferDesc);

            indexBufferDesc.storage_type = StorageType_HostVisible;
            Holder<BufferHandle> indexbufferStaging = context->createBuffer(indexBufferDesc);

            indirectBufferDesc.storage_type = StorageType_HostVisible;
            Holder<BufferHandle> indirectBufferStaging = context->createBuffer(indirectBufferDesc);

            matBufferDesc.storage_type = StorageType_HostVisible;
            Holder<BufferHandle> matBufferStaging = context->createBuffer(matBufferDesc);

            transformBufferDesc.storage_type = StorageType_HostVisible;
            Holder<BufferHandle> transformBufferStaging = context->createBuffer(transformBufferDesc);

            //copy the staging buffers to device visible buffers
            {
                VulkanContext* vkCtx = dynamic_cast<VulkanContext*>(this->context);
                std::unique_ptr<VulkanCommandBuffer> vulkanCmdBuffer = VulkanCommandBuffer::CreateCommandBuffer(vkCtx, immediateCmds);

                vulkanCmdBuffer->copyBuffer(vertexBufferStaging, buffer.data(), vertexBufferDesc.size);
                vulkanCmdBuffer->copyBuffer(indexbufferStaging, indicesBuffer.data(), indexBufferDesc.size);
                vulkanCmdBuffer->copyBuffer(indirectBufferStaging, indirectCmd.data(), indirectBufferDesc.size);
                vulkanCmdBuffer->copyBuffer(matBufferStaging, materialsGPU.data(), matBufferDesc.size);
                vulkanCmdBuffer->copyBuffer(transformBufferStaging, mesh.m_transforms.data(), transformBufferDesc.size);

                vulkanCmdBuffer->cmdCopyBufferToBuffer(vertexBufferStaging, resources->vertexBuffer);
                vulkanCmdBuffer->cmdCopyBufferToBuffer(indexbufferStaging, resources->indexBuffer);
                vulkanCmdBuffer->cmdCopyBufferToBuffer(indirectBufferStaging, resources->indirectCommandsBuffer);
                vulkanCmdBuffer->cmdCopyBufferToBuffer(matBufferStaging, resources->material);
                vulkanCmdBuffer->cmdCopyBufferToBuffer(transformBufferStaging, resources->transform);

                immediateCmds->submit(*vulkanCmdBuffer->getCommandBufferWrapper());
                VkFence submitFence = vulkanCmdBuffer->getCommandBufferWrapper()->fence_;
                if (submitFence != VK_NULL_HANDLE)
                    vkWaitForFences(vkCtx->getDevice(), 1, &submitFence, VK_TRUE, UINT64_MAX);
                GAIA_CORE_INFO("Finished Loading");
            }
        }
    }
}
